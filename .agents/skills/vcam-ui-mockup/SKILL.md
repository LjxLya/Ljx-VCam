---
name: vcam-ui-mockup
description: >-
  Use this skill whenever designing or modifying VCam iOS floating menu UI in
  menu_ui.m (Main menu, Adjust panel, Light panel, 6-slot storage, floating
  pill, or color picker). Produces an interactive 1:1 iOS UI mockup for user
  sign-off before editing Objective-C code.
---

# VCam iOS UI 原型设计与评审流程

在修改 `menu_ui.m` 的任何界面布局或交互前，先制作可交互的 1:1 iOS 悬浮面板原型供用户确认定稿。

## 现有面板尺寸与视觉规范（以 `menu_ui.m` 为准）
- **面板材质**：`UIBlurEffectStyleSystemMaterialDark`（深色毛玻璃 `rgba(28,28,32,0.88)` + `blur(22px)`），圆角 `22 pt`，细边框 `1 pt rgba(255,255,255,0.15)`。
- **各面板参考尺寸**：
  - 主菜单（`VCamSubmenuModeMain`）：竖屏 `326 × 352 pt`（展开日志 `500 pt`），横屏 `440 × 336 pt`
  - 画面调整（`VCamSubmenuModeAdjust`）：`288 × 206 pt`
  - 补光参数（`VCamSubmenuModeLight`）：`304 × 216 pt`
  - 照片/视频 6 槽储存（`PhotoSlots` / `VideoSlots`）：`312 × 218 pt`
  - 悬浮启动药丸：`54 × 34 pt`（闲置 3 秒透明度降为 `0.55`）
  - 镂空取色环：`42 × 42 pt`（双黑环 + 中间实采色环，中心镂空，不贴边吸附）
- **常用色值**：
  - 返回 / 链接蓝：`#61ADFF`（`rgba(0.38, 0.68, 1.0, 1.0)`）
  - 启用 / 当前使用绿：`#33D98C`（`rgba(0.20, 0.85, 0.55, 1.0)`）
  - 照片主题蓝：`rgba(0.18, 0.46, 0.88, 1.0)`
  - 视频主题青蓝：`rgba(0.18, 0.54, 0.78, 1.0)`
  - 补光激活琥珀：`rgba(0.95, 0.65, 0.22, 1.0)`
  - 紧凑按键底色：`rgba(255, 255, 255, 0.12)`，圆角 `8 pt`，高度 `30 pt`

## 执行步骤
1. 先阅读 `menu_ui.m` 中对应面板的当前约束代码（`build*MenuInContainer:` 与 `updatePanelForDeviceOrientation:`），核实真实宽高与控件排布。
2. 结合悬浮穿透场景（尽量紧凑、少遮挡底层相机预览、避免文字堆砌）设计 2–3 套有明确取舍的方案，并标明推荐方案。
3. 使用 `generative_ui` 规范创建自包含的交互式 HTML 原型（内联高度控制在 `<= 450px`，支持点击切换方案与模拟核心操作），并通过 `<agent-embed>` 展示给用户。
4. 待用户明确选定方案与交互细节后，再修改 `menu_ui.m`，并确认：
   - 所有可点击控件均为 `UIControl` 子类，确保 `VCamPassThroughView` 命中测试与面板拖动手势不冲突；
   - `UIStackView` 固定宽度的子控件添加显式宽度约束，防止 `DistributionFill` 误拉伸；
   - `updatePanelForDeviceOrientation:` 中竖屏/横屏尺寸与实际内容高度匹配无裁切。
