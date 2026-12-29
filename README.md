# 华助浏览器 · HuaZhu Browser

华助浏览器 **1.0.1** 是 [华助](https://github.com/ADCharles/HuaZhu) 的 Windows 浏览器项目。你可以在华助中从侧栏打开网页，也可以从这里的源码构建一个自带标签栏、地址栏和菜单的桌面浏览器。

项目基于 [Chromium 158.0.8127.108](https://chromium.googlesource.com/chromium/src/+/refs/tags/158.0.8127.108)。窗口由 Chromium Views 创建，每个标签的网页、导航记录和渲染进程由 Chromium 管理。仓库保存华助的原生窗口实现、内置页面、构建工具和相对于上游的补丁。初次阅读可以从 [窗口工厂](native/browser_window_factory.cc) 和 [工具栏](native/browser_toolbar.cc) 开始。

## 和华助一起使用

华助的配套版本有两种呈现方式，分别是主应用里的侧栏和可独立移动的桌面窗口。两者都能显示同一组浏览器会话中的标签。**配套版移出的窗口仍属于这次联动会话**，和从本仓库单独构建后启动的窗口有不同的使用范围。

| 操作 | 华助主应用 | 配套浏览器 |
| --- | --- | --- |
| 打开网页 | 根据用户操作选择侧栏、现有标签或新窗口，安排显示区域与焦点 | 在对应的浏览器配置文件中创建或选中标签，完成导航 |
| 操作标签 | 提供切换、关闭、前进、后退、刷新和停止等操作 | 维护标签顺序和活动标签，返回标题、可见网址、图标、加载状态及前进后退是否可用 |
| 移动标签 | 提供“在独立窗口打开”和“移回侧栏”入口，接收移入的标签 | 检查目标窗口及配置文件，再把原标签移交给目标窗口 |
| 会话和偏好 | 在需要登录的入口准备当前用户获准使用的站点会话，可提供外观和代理偏好 | 在对应配置文件中准备站点状态后再导航，按设置选择是否跟随应用偏好 |

一次标签移动只在同一浏览器会话、同一 Chromium 配置文件（`Profile`）的兼容窗口间进行。浏览器通过标签模型转移原有的 `WebContents`，所以页面的前进后退记录可以随标签一起移动。普通、无痕及其他用户的配置文件各自隔离。网页自身触发的重新加载仍由网站和 Chromium 处理。

**试一试标签移动。** 在配套版的华助侧栏打开 `https://example.org/`，再在同一个标签中访问 `https://example.com/`。从标签菜单选择“在独立窗口打开”，在新窗口里后退，随后选择“移回侧栏”。回到侧栏后，可以从当前标签前进到第二个地址。这也能区分移动原标签与另开链接两种行为。

### 单独运行时

本仓库构建的 `HuazhuBrowser.exe` 自行创建窗口并接收普通网址。只需启动浏览器，标签、设置、下载和历史记录都可在本地使用。登录状态、站点权限、扩展和浏览记录归当前浏览器配置文件管理。

侧栏宿主、双向状态同步、应用登录会话的准备及标签回送由华助配套环境提供。单独启动的浏览器不会自动接入已运行的主应用，也不会继承华助的登录状态。其他应用可以通过 Windows 的进程启动方式传入网页地址。若网址需要登录，可在打开的网页中完成登录。地址参数只传正常网页链接。

## 源码导览

| 位置 | 主要职责 |
| --- | --- |
| [native/](native/) | `BrowserWindowWidget` 创建顶层窗口，`BrowserPageView` 跟随 `TabStripModel` 切换内容。`BrowserToolbar` 处理标签、地址输入、默认搜索、菜单和扩展动作。窗口同时协调查找、全屏、模态对话框和停靠式开发者工具。 |
| [webui/new_tab/](webui/new_tab/) | 从 Chromium 常用网站服务读取本地磁贴，按来源去重并过滤登录链接。 |
| [webui/history/](webui/history/) · [webui/downloads/](webui/downloads/) · [webui/shared/](webui/shared/) | 使用各自的 Mojo 数据源，共用记录列表、搜索和日期显示。 |
| [webui/settings/](webui/settings/) · [webui/extensions/](webui/extensions/) | 读写浏览器偏好，管理站点权限、搜索引擎、网络代理和已安装的扩展。 |
| [webui/profile_picker/](webui/profile_picker/) · [native/signin/](native/signin/) | 配置文件选择器及其 WebUI 控制器。 |
| [patches/](patches/) | 依次接入 Windows 产品标识、WebUI 资源、Views、窗口与浏览器公共组件。 |
| [tools/prepare.py](tools/prepare.py) | 检查上游提交，按清单把补丁与新增文件合为一次 Git 工作树操作。 |
| [tools/credits.py](tools/credits.py) | 从实际构建生成的组件声明整理离线许可页。 |

开发时可以直接修改 `native/` 和 `webui/`。准备工具将原生文件映射到 `chrome/browser/ui/huazhu/`，将配置文件选择器接入 Chromium 对应的登录界面目录，并将页面映射到 `chrome/browser/resources/` 下的相应模块。页面中的 JavaScript 通过上游 `build_webui` 的 TypeScript 目标输出，模块导入仍使用 `.js`。

## 从公开源码构建

以下示例使用 Windows x64 和 PowerShell 7.4 或更新版本。完整构建需要独立的 Chromium 源码目录，建议选择路径较短、没有空格的 NTFS 目录。工具只依赖 Git 和 Python 3.11 以上版本，编译 Chromium 还需要 [depot_tools](https://chromium.googlesource.com/chromium/tools/depot_tools.git)、Visual Studio 2026 的 C++ 桌面开发组件、Windows 11 SDK 和调试工具。具体组件和首次初始化步骤可参考[这一版本的 Windows 构建说明](https://chromium.googlesource.com/chromium/src/+/5ff9b21a37fbc784561076fb23670ae4694bb605/docs/windows_build_instructions.md)。

请先完成 `depot_tools` 的 Windows 初始化，将它放在 `PATH` 前部，并按上游说明让 Git 保留源码的 LF 换行。示例从本仓库根目录开始，在旁边新建一份独立的 Chromium 检出目录。

```powershell
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
$env:DEPOT_TOOLS_WIN_TOOLCHAIN = '0'
$browser = (Get-Location).Path
$spec = Get-Content -Raw .\chromium.json | ConvertFrom-Json
$checkout = New-Item -ItemType Directory -Path ..\chromium-huazhu
Set-Location $checkout.FullName
fetch --nohooks --no-history chromium
Set-Location .\src
git fetch --no-tags --depth=1 origin "refs/tags/$($spec.tag)"
if ((git rev-parse 'FETCH_HEAD^{commit}') -ne $spec.commit) {
    throw '上游标签与 chromium.json 的提交不同'
}
git switch --detach $spec.commit
gclient sync --revision "src@$($spec.commit)"
```

[chromium.json](chromium.json) 固定了标签、提交、补丁顺序和修改前后的文件摘要。第一条命令只读检查目标路径和补丁。第二条在检查通过后写入这份专用的 `src` 工作树，保留 Git 暂存区。已完整应用时会识别现有结果，遇到部分应用、同名新增文件或基线差异时会提示检查。

```powershell
$src = (Get-Location).Path
python.exe -B "$browser\tools\prepare.py" --check $src
python.exe -B "$browser\tools\prepare.py" --apply $src
```

[args.gn](args.gn) 选择 x64、Chromium 公开资源与编解码配置，并打开 `is_huazhu_browser` 和完整的组件许可页。补丁中有针对 Windows 可执行文件名和资源的修改，建议为其他 Chromium 构建保留各自的源码目录。

```powershell
New-Item -ItemType Directory -Path .\out\Huazhu | Out-Null
Copy-Item -LiteralPath "$browser\args.gn" -Destination .\out\Huazhu\args.gn
gn gen out/Huazhu
gn desc out/Huazhu //chrome:chrome_dll deps --all |
    Select-String -SimpleMatch '//chrome/browser/ui/huazhu:browser_window_factory'
autoninja -C out/Huazhu chrome
```

`gn desc` 应列出华助的窗口工厂。编译目标沿用 Chromium 的 `chrome`，输出程序为 `out\Huazhu\HuazhuBrowser.exe`。运行时保留同目录的 DLL、资源包和语言文件。华助版本见 [VERSION](VERSION) 和“设置 → 关于华助浏览器”，内核版本可在 `chrome://version/` 中查看。

### 运行示例

在刚才的 `src` 目录运行以下命令。示例把测试配置放在输出目录下，两次启动使用同一份测试配置，第二次请求打开新窗口。

```powershell
$exe = Join-Path $src 'out\Huazhu\HuazhuBrowser.exe'
$demo = Join-Path $src 'out\Huazhu\DemoProfile'
& $exe "--user-data-dir=$demo" 'https://example.org/'
& $exe "--user-data-dir=$demo" --new-window 'https://example.com/'
```

可以用 `Ctrl+L` 聚焦地址栏，`Ctrl+T` 新建标签，`Ctrl+W` 关闭当前标签。用地址栏打开 `chrome://history/`、`chrome://downloads/`、`chrome://extensions/` 和 `chrome://settings/`，即可检查各内置页面。调试网页时可从菜单打开开发者工具。

## 运行测试

在本仓库根目录运行。离线用例使用 Git、Python 3.11+ 和 Node.js 24+，只用标准库。WebUI 测试在 Node.js 中替代浏览器提供的 Mojo 端点，执行页面模块本身的筛选、分页、下载定位和偏好校验逻辑。

```powershell
python.exe -B -m unittest discover -s tests -v
node.exe --test tests/webui.test.mjs
```

如果希望独立核对公开基线，可以运行以下联网检查。它从 Chromium Gitiles 获取标签和涉及的源文件，读取失败时尝试同一提交的 [Chromium 镜像](https://github.com/chromium/chromium)。检查在内存中逐段比对位置和上下文，校验修改前后的摘要及新增文件内容。完整编译、链接和窗口交互可按前面的构建与运行示例进一步验证。

```powershell
python.exe -B tests/verify_upstream.py
```

## 来源和许可

华助项目代码的许可见 [LICENSE](LICENSE)。Chromium 代码片段、上游派生文件和图标各自的来源、版权及许可全文见[第三方声明](THIRD_PARTY_NOTICES.md)。构建后可以在 `chrome://credits/` 阅读 Chromium 的组件许可。从 `src` 目录运行以下命令，还可以将本次构建的组件声明和仓库随附的第三方许可整理成一份可离线阅读的 HTML 文件。

```powershell
python.exe -B "$browser\tools\credits.py" .\out\Huazhu\gen\components\resources\about_credits.html .\out\Huazhu\credits.html
```
