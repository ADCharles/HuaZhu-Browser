# 华助浏览器 1.0.1 的源码来源与第三方声明

华助浏览器的 Windows 窗口、页面容器、内置页面和资源准备逻辑源自华助项目的 Chromium 原生实现。独立版本使用 Views 实现标签栏和地址栏，页面直接连接 Chromium 的 WebUI 数据源。项目自有部分适用根目录的 [LICENSE](LICENSE)。下列上游代码、图标和许可文本保留各自的版权和许可条件。

## Chromium

[Chromium 158.0.8127.108](https://chromium.googlesource.com/chromium/src/+/refs/tags/158.0.8127.108) 对应提交 [5ff9b21a37fbc784561076fb23670ae4694bb605](https://chromium.googlesource.com/chromium/src/+/5ff9b21a37fbc784561076fb23670ae4694bb605)。版本号来自该提交的 [chrome/VERSION](https://chromium.googlesource.com/chromium/src/+/5ff9b21a37fbc784561076fb23670ae4694bb605/chrome/VERSION)。

**Copyright 2015 The Chromium Authors**。Chromium 根目录的 BSD 三条款许可见[上游 LICENSE](https://chromium.googlesource.com/chromium/src/+/5ff9b21a37fbc784561076fb23670ae4694bb605/LICENSE) 与[随附全文](licenses/Chromium.txt)。各源文件的版权年份和署名以对应文件为准。

| 仓库中的位置 | 对应上游内容 |
| --- | --- |
| [patches/](patches/) | 差异中的上下文、移动或拆分的 Chromium 源码和构建规则。每段 `diff --git` 的路径相对于上游 `src` 根目录，固定提交及摘要见 [chromium.json](chromium.json)。 |
| [native/browser_window_widget.cc](native/browser_window_widget.cc) 和[头文件](native/browser_window_widget.h) | 窗口接口、布局与生命周期部分参考并改编自 [WebUIBrowserWindow](https://chromium.googlesource.com/chromium/src/+/5ff9b21a37fbc784561076fb23670ae4694bb605/chrome/browser/ui/webui_browser/webui_browser_window.cc) 及其[头文件](https://chromium.googlesource.com/chromium/src/+/5ff9b21a37fbc784561076fb23670ae4694bb605/chrome/browser/ui/webui_browser/webui_browser_window.h)，Copyright 2025 The Chromium Authors。 |
| [native/signin/huazhu_profile_picker_ui.cc](native/signin/huazhu_profile_picker_ui.cc) | 配置文件选择器适配 [ProfilePickerUI](https://chromium.googlesource.com/chromium/src/+/5ff9b21a37fbc784561076fb23670ae4694bb605/chrome/browser/ui/webui/signin/profile_picker_ui.cc)，Copyright 2020 The Chromium Authors。 |
| [webui/](webui/) | 页面与 [Chromium WebUI](https://chromium.googlesource.com/chromium/src/+/5ff9b21a37fbc784561076fb23670ae4694bb605/chrome/browser/ui/webui/) 及其公开源码中的 Mojo 定义配合使用，绑定代码由上游构建生成。 |

## 图标

[设置页](webui/settings/huazhu_settings.html) 的导航栏使用 [Lucide 0.468.0](https://github.com/lucide-icons/lucide/tree/0.468.0/icons) 的八个图标，按显示顺序为 `panels-top-left`、`fingerprint`、`palette`、`languages`、`globe`、`key-round`、`network` 和 `badge-info`。Lucide 对源自 Feather 的部分保留 Cole Bemis 的 MIT 署名，其他部分由 Lucide Contributors 按 ISC 许可提供。

| 项目 | 版权和许可 | 许可全文 |
| --- | --- | --- |
| Lucide 0.468.0 | Lucide Contributors 2022，ISC。源自 Feather 的部分见上游文件中的 Cole Bemis 2013–2022 署名。 | [上游](https://github.com/lucide-icons/lucide/blob/0.468.0/LICENSE) · [本地](licenses/Lucide.txt) |
| Feather 4.29.2 | Copyright (c) 2013–2023 Cole Bemis，MIT。随附此版本的许可供查阅 Feather 部分的原始条款。 | [上游](https://github.com/feathericons/feather/blob/v4.29.2/LICENSE) · [本地](licenses/Feather.txt) |

## 复核与分发

以下 SHA-256 对应从上述版本取得的 UTF-8 许可文件原始字节，换行为 LF。

| 文件 | SHA-256 |
| --- | --- |
| `licenses/Chromium.txt` | `368cca1106be99d39ecd32a38d8305585d802a475effb66380b91ffc9bcf709b` |
| `licenses/Lucide.txt` | `1e7290b35280a048667bbf0ebabac1c7fd52a75300e8b2946ac165715997f2bc` |
| `licenses/Feather.txt` | `308028e93fcf84972523cdf6e616f73168546b4953895f516d01287f16fe7bee` |

再分发相关源码时，请一并保留适用的版权声明、许可条件和免责声明。分发编译产物时，可在随附文档或材料中提供适用的许可文本。Chromium 还会引入其他组件，具体清单随构建目标和选项变化。

[args.gn](args.gn) 启用 `generate_about_credits`。Chromium 的[许可生成工具](https://chromium.googlesource.com/chromium/src/+/5ff9b21a37fbc784561076fb23670ae4694bb605/tools/licenses/licenses.py) 生成 `about_credits.html`，可通过 `chrome://credits/` 查阅。[离线整理工具](tools/credits.py) 将该文件中的组件声明与上表三份文本放在同一页面。发布构建时，建议将原始清单一同保留，并按实际随附组件的条款核对源码提供方式及其他分发义务。
