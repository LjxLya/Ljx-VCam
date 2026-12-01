---
name: vcam-release
description: >-
  Use this skill when bumping the VCam iOS version, preparing modified files
  for GitHub commit, triggering the macOS Theos DEB build via GitHub Actions,
  or promoting a release to Latest on LjxLya/vcsm-obs.
---

# VCam iOS 版本发布与自动编包流程

## 1. 版本号同步检查
发版前必须保证以下两处版本号完全一致（如 `0.1.81`）：
- `control` 第 3 行：`Version: <ver>`
- `vcam_shared.m`：`NSString * const VCamRuntimeVersion = @"<ver>";`

如为正式发布（合并到 `main`），同步更新 `README.md` 中的：
- 顶部「最新正式版下载」版本与 `.deb` 下载直链
- 「安装与使用步骤」中的 Release 链接与日志版本号示例
- 「版本更新日志」最新一条记录

## 2. 编码与换行校验（Windows 必做）
提交前用 PowerShell 确认所有被修改文件均为 **UTF-8（无 BOM）+ LF（`\n`）**：
```powershell
$utf8NoBom = New-Object System.Text.UTF8Encoding($false)
foreach ($f in @("menu_ui.m","control","vcam_shared.m")) {
  $text = [System.IO.File]::ReadAllText($f, $utf8NoBom) -replace "`r`n","`n"
  [System.IO.File]::WriteAllText($f, $text, $utf8NoBom)
  $b = [System.IO.File]::ReadAllBytes($f)
  Write-Output "$f : $($b.Length) bytes, hasCR=$($b -contains 13), hasBOM=$($b.Length -ge 3 -and $b[0] -eq 0xEF -and $b[1] -eq 0xBB -and $b[2] -eq 0xBF)"
}
```
所有文件必须输出 `hasCR=False, hasBOM=False`。

## 3. 提交与分支策略
- **预发布测试**：提交至 `feat/<topic>` 分支，`.github/workflows/build.yml` 自动运行 C 回归测试、编译 `rootless` + `RootHide` `.deb`，并创建 `v<ver>` **Pre-release**。
- **正式发布**：提交或 PR 合并至 `main` 分支，CI 自动编译并将 `v<ver>` 设为 **Latest 正式版**（`--prerelease=false --latest`）。
- 若本机未安装 `git` / `gh`，可通过内置浏览器登录 GitHub 后使用 `https://github.com/LjxLya/vcsm-obs/upload/<branch>` 一次性上传全部修改文件为单次提交。

## 4. 构建与产物验收
1. 打开 `https://github.com/LjxLya/vcsm-obs/actions` 确认 `Build VCam DEB packages` 运行为 **Success**（缓存命中时约 50–60 秒）。
2. 打开 `https://github.com/LjxLya/vcsm-obs/releases/tag/v<ver>` 确认同时包含：
   - `vcam-roothide-<ver>-obs-cn.deb`
   - `vcam-rootless-<ver>-obs-cn.deb`
3. 提醒用户安装新 `.deb` 后必须 **Respring**（或 `killall mediaserverd`），并在日志中确认 `相机服务版本：<ver>`。
