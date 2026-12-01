---
name: vcam-debug-triage
description: >-
  Use this skill when the user reports a bug, crash, SpringBoard respring,
  camera preview stutter, black screen, WebRTC artifact, or pastes diagnostic
  logs from VCam iOS ("查看日志 / 复制日志").
---

# VCam iOS 真机问题与诊断日志排错清单

当用户提供报错现象或粘贴「复制日志」输出时，按以下维度快速定位对应源码文件：

## 1. SpringBoard 注销重启（Respring / Jetsam / Watchdog）
- **重点文件**：`menu_ui.m`（`VCamCaptureScreenPatchSynchronously`、`VCamSampleLiveScreenColor`）、`frame_publisher.m`
- **检查点**：
  - 确认屏幕抓图仅在主线程执行，且 `_UICreateScreenUIImage` 返回对象用 `__bridge_transfer UIImage *` 释放；
  - 检查 `sLiveScreenPausedUntil`（前台 App 切换暂停 1.5s）与捕获间隔退避逻辑；
  - 检查高频定时器（`samplePickerColor`、`refreshStatusTimer`）是否误触发同步 plist 磁盘写入或重型 CoreImage 渲染。

## 2. 相机未替换 / 黑屏 / 版本不一致
- **重点日志字段**：`相机服务注入`、`相机服务版本`、`BWNodeOutput 钩子`、`素材文件访问`、`视频帧抽取`
- **重点文件**：`Tweak.x`、`vcam_shared.m`、`vcam_shm.m`、`image_utils.m`
- **检查点**：
  - 若 `相机服务版本` 提示「菜单是 X，相机进程还没换成新版本」，提示用户执行 Respring / `killall mediaserverd`（iOS 18+ 同时注意 `cameracaptured`）；
  - 若 `视频帧抽取` 显示 `JPEG 回退` 而非 `SHM 共享内存`，排查 `vcam_shm.m` 中 `/tmp/VCamMedia/live-frame.shm` 权限（`0666`/`0777`）与 RootHide 沙盒路径映射。

## 3. 画面卡顿 / 跳动 / 高拷贝耗时
- **重点日志字段**：`相机线程拷贝`（应 ~1 ms）、`渲染线程耗时`（应 ~5 ms）、`相机缓冲`、`几何拒绝`、`跳过帧`
- **重点文件**：`image_utils.m`、`frame_publisher.m`、`tools/geometry_ring_test.c`
- **检查点**：
  - 核对高像素辅助缓冲（`> 5.2 MP`）是否触发 1 Hz 限频，避免挤占实时预览环缓冲；
  - 修改环缓冲或 SHM 逻辑后，确保 `tools/geometry_ring_test.c` 与 `tools/shm_ring_test.c` 的断言覆盖新边界。

## 4. WebRTC (WHEP) / H.264 推流花屏、绿块或断连
- **重点日志字段**：`OBS 直播状态`、`OBS 错误`、`OBS 重连次数`
- **重点文件**：`webrtc_whep_decoder.m`、`h264_tcp_decoder.m`、`frame_publisher.m`
- **检查点**：
  - 确认 OBS 端 `B 帧 = 0`、关键帧间隔 `1s`、放行端口 `TCP 8889 / UDP 8189 / TCP 8189`（或 H.264 `TCP 9000`）；
  - 代码侧检查 RTP 序列号断层检测、FU-A 尾包校验、IDR 门控与 0.5s RTCP PLI 触发逻辑。

## 5. 视频 6 槽位置比例记忆 / 快捷切换异常
- **重点文件**：`menu_ui.m`、`vcam_shared.m`
- **检查点**：
  - 核对 `VideoSlot_0..5` 与 `VideoSlotTransform_0..5` 的读写顺序：切换视频前必须先保存原活动视频槽位，再在修改 `VCamMediaPathKey` 之前应用目标槽位 `OffsetX / OffsetY / Zoom / Rotation`；
  - 确认导入/更换视频时已重置新槽位为默认居中 `1.0×`，且未误覆盖其他视频槽位。
