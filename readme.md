<p align="center">
  <img src="src/gfx/appx/SumatraPDF_StoreLogo_150x150.png" width="112" alt="SumatraX logo">
</p>

<h1 align="center">SumatraX</h1>

<p align="center"><strong>A lightweight Windows document reader with a focused UI and Markdown math.</strong></p>

<p align="center">
  <a href="https://github.com/yuzhounh/SumatraX/releases/latest"><img src="https://img.shields.io/github/v/release/yuzhounh/SumatraX?style=flat&amp;color=0969da&amp;label=Release" alt="Latest stable release"></a>
  <a href="COPYING"><img src="https://img.shields.io/badge/License-GPL--3.0-f59e0b?style=flat" alt="License: GPL-3.0"></a>
  <img src="https://img.shields.io/badge/Platform-Windows-0078d4?style=flat" alt="Platform: Windows">
  <img src="https://img.shields.io/badge/C%2B%2B-Win32-00599c?style=flat&amp;logo=cplusplus&amp;logoColor=white" alt="C++: Win32">
</p>

<p align="center">
  <a href="https://github.com/yuzhounh/SumatraX/releases/latest">下载发布版</a> · <a href="#快速开始">快速开始</a> · <a href="COPYING">开源协议</a>
</p>

SumatraX 是基于 SumatraPDF 深度定制的专注、极简型多格式文档阅读器。在保持极速启动与超低资源占用的同时，强化了窗口布局记忆、极简界面交互以及增强的 Markdown 与 LaTeX 数学公式渲染体验。

当前版本为 **SumatraX 3.7.22619 Rev.3**，基于官方预发布版 3.7.22619（2026-10-01，提交 `181dcfa3f8888ea36c66189ac0658dc100603332`）。

<p align="center">
  <img src="docs/screenshot.png" width="800" alt="SumatraX main window" />
</p>

## 功能特点

- **固定与记忆窗口位置**：精准记忆上次关闭时的窗口尺寸与屏幕位置，新窗口原位保持打开，杜绝多窗口错位层叠困扰
- **极简专注界面（Minimal Viewer）**：右上角汉堡菜单按阅读任务组织，打开、查找和打印直接可见；设置使用可搜索的侧栏分类与分组卡片，保留保存／取消及主题预览恢复
- **保留原版功能**：汉堡菜单中的“完整菜单”或右键点击汉堡按钮均可打开完整旧菜单，原命令与快捷键保持
- **现代化标签页设计**：支持原生 `+` 新建标签按钮、Chrome 风格标签快速搜索下拉列表与柔和圆角视觉
- **图片自动深色界面**：活动标签为图片时整个窗口使用深色，切回 PDF 恢复原来的主题；多个窗口互不影响，PDF 页面颜色保持不变，图片切换不再闪白
- **滚动条主题即时更新**：切换浅色、深色主题后，横向和纵向悬浮滚动条立即更新颜色，保持滚动位置与自动隐藏状态
- **多格式支持**：PDF、EPUB、MOBI、CBZ、CBR、FB2、CHM、XPS、DjVu 全能解析
- **增强 Markdown 渲染**：居中排版优化，原生支持 LaTeX 行内与块级数学公式排版
- **单文件独立便携**：完全独立命名与隔离配置（`SumatraX-settings.txt`），可与官方 SumatraPDF 并行使用互不干扰

## 快速开始

在 [发布页](https://github.com/yuzhounh/SumatraX/releases/latest) 下载 Windows x64 安装版（`.exe`）或便携版（`.zip`）。便携版解压后即可运行；两种版本都可与官方 SumatraPDF 并行使用。

打开 PDF、EPUB、MOBI 或 Markdown 文件即可阅读。

## 更多信息

运行 `bun cmd/build.ts -rel` 编译 x64 发布版，并自动同步 `out/rel64`、`out/release-3.7.22619-r3` 和 `out/release-3.7.22619-r3/SumatraX-v3.7.22619-r3-x64` 中的程序及便携 ZIP。发布路径从源码中的官方基线与 SumatraX 修订号生成。单文件版使用静态构建；现有设置文件不被覆盖。

- [官方网站](https://www.sumatrapdfreader.org/free-pdf-reader)
- [使用手册](https://www.sumatrapdfreader.org/manual)
- [开发者文档](https://www.sumatrapdfreader.org/docs/Contribute-to-SumatraPDF)

## 版本规则

- 界面、文件属性和安装信息使用 `3.7.22619 Rev.3`；Git 标签与发布包使用 `v3.7.22619-r3`。
- 官方基线仅在实际整合相应官方代码后更新。
- SumatraX 修订号由 `src/Version.h` 中的 `SUMATRAX_REVISION` 统一定义，从 `Rev.1` 开始，每次正式发布递增；普通修改和重复编译不递增。
- 整合官方新版时修订号继续递增，不归零。
- Windows 数字版本使用四段：正式基线为“主版本、次版本、补丁号、修订号”，预发布基线为“主版本、次版本、官方构建号、修订号”；当前为 `3.7.22619.3`。完整官方基线始终保留在显示版本中。

## 开源协议

本项目基于 (A)GPLv3 许可开源，部分代码采用 BSD 许可（详见 AUTHORS）。
