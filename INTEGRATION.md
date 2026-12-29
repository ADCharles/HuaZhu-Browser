# 从 Windows 应用打开网页

其他软件可通过本机的 `HuazhuBrowser.exe` 打开网页。调用时先查询浏览器支持的操作，再把一个完整的网址交给浏览器。

## 查询可用操作

```text
HuazhuBrowser.exe --huazhu-api=v1.capabilities
```

调用方需要接收标准输出。查询成功后浏览器返回 0，并在标准输出中写入一行 UTF-8 编码的 JSON。查询不会打开浏览器窗口。

```json
{"protocol":"huazhu-browser","version":1,"actions":["open","capabilities"],"schemes":["https","http"]}
```

## 打开网页

```text
HuazhuBrowser.exe --huazhu-api=v1.open -- https://example.org/
```

在 `--` 后传入一个完整的 HTTP 或 HTTPS 网址。浏览器会拒绝本地文件、内部页面、含有用户名或密码的地址和多余的地址参数。浏览器可能持续运行，调用方可以在启动进程后继续自己的工作。页面加载状态由浏览器显示。

## Python 示例

```python
import json
import subprocess


def open_page(browser, url):
    result = subprocess.run(
        [browser, "--huazhu-api=v1.capabilities"],
        capture_output=True, timeout=10, check=True,
    )
    info = json.loads(result.stdout)
    if (info.get("protocol") != "huazhu-browser"
            or info.get("version") != 1
            or "open" not in info.get("actions", [])):
        raise RuntimeError("当前浏览器不支持从应用打开网页")
    return subprocess.Popen([browser, "--huazhu-api=v1.open", "--", url])
```

调用时将浏览器的完整文件路径传给 `browser`，将网页地址传给 `url`。登录状态和浏览数据由浏览器管理。华助侧栏与独立窗口之间的标签移动由华助配套版提供，使用同一个浏览会话。

[构建浏览器](BUILD.md) · [返回项目首页](README.md)
