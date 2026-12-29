"""Check or apply the Windows source overlay to a dedicated Chromium checkout."""

import argparse
import hashlib
import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path

if __package__:
    from . import credits
else:
    import credits

ROOT = Path(__file__).resolve().parents[1]
SPEC = json.loads((ROOT / "chromium.json").read_text(encoding="utf-8"))
RESOURCE = "chrome/browser/resources"
UI = "chrome/browser/ui"
NATIVE = (
    "BUILD.gn", "browser_page_view.cc", "browser_page_view.h",
    "browser_address.h", "browser_toolbar.cc", "browser_toolbar.h", "download_activity.cc",
    "download_activity.h", "browser_window_factory.cc",
    "browser_window_widget.cc", "browser_window_widget.h", "confirmation_style.h",
)
PAGES = {
    "profile_picker": ("BUILD.gn", "profile_picker.css", "profile_picker.html",
                       "profile_picker.ts"),
    "new_tab": ("huazhu_new_tab.html", "huazhu_new_tab.js"),
    "history": ("huazhu_history.html", "huazhu_history_bridge.js"),
    "downloads": ("huazhu_downloads.html", "huazhu_downloads_bridge.js"),
    "extensions": ("huazhu_extensions.html", "huazhu_extensions_bridge.js",
                   "huazhu_extensions_page.js", "extensions.css"),
    "settings": ("huazhu_settings.html", "huazhu_settings_bridge.js",
                 "huazhu_settings_page.js"),
}


def git(src, *args, data=None):
    result = subprocess.run(
        ["git", "--no-optional-locks", "-C", str(src), *args],
        input=data, capture_output=True, check=False)
    if result.returncode:
        raise ValueError(result.stderr.decode("utf-8", "replace").strip()
                         or "Git 检查未通过，请确认源码工作树的状态。")
    return result.stdout


def checked_path(root, name):
    if (not re.fullmatch(r"[A-Za-z0-9_-]+(?:/[A-Za-z0-9_.-]+)+", name)
            or any(part.startswith(".") for part in name.split("/"))):
        raise ValueError(f"路径格式异常 {name!r}")
    path = root / name
    if path.resolve() != path or path.is_symlink():
        raise ValueError(f"路径包含重定向 {name}")
    return path


def read_source(name):
    data = checked_path(ROOT, name).read_bytes().replace(b"\r\n", b"\n")
    data.decode("utf-8")
    if b"\0" in data or not data.endswith(b"\n"):
        raise ValueError(f"需要以换行结束的 UTF-8 文本 {name}")
    return data


def chromium_credits(src):
    generator = checked_path(src, "tools/licenses/licenses.py")
    # The upstream CLI requires a filename. Keep it outside the source overlay.
    with tempfile.NamedTemporaryFile(suffix=".html", delete=False) as output:
        path = Path(output.name)
    try:
        result = subprocess.run(
            [sys.executable, "-B", str(generator), "credits", "--target-os=win", str(path)],
            cwd=src, check=False)
        if result.returncode:
            raise ValueError("第三方组件许可生成失败，请检查源码与依赖是否完整。")
        return path.read_text(encoding="utf-8")
    finally:
        path.unlink(missing_ok=True)


def overlay(credit_source=None):
    files = {}

    def add(name, dest):
        data = read_source(name)
        if name == "webui/settings/huazhu_settings.html":
            marker = b"<!-- huazhu-licenses -->"
            if data.count(marker) != 1:
                raise ValueError("设置页缺少唯一的开源软件声明位置。")
            data = data.replace(marker, credits.disclosures(credit_source).encode("utf-8"))
        if dest.endswith(".js"):
            # build_webui emits .js through its TypeScript target.
            dest = dest[:-3] + ".ts"
            data = b"// @ts-nocheck\n" + data
        if dest in files:
            raise ValueError(f"重复的目标文件 {dest}")
        files[dest] = data

    for name in NATIVE:
        add("native/" + name, f"{UI}/huazhu/{name}")
    picker = "signin/huazhu_profile_picker_ui.cc"
    add("native/" + picker, f"{UI}/webui/{picker}")
    for page, names in PAGES.items():
        directory = {"new_tab": "new_tab_page_third_party",
                     "profile_picker": "signin/huazhu_profile_picker"}.get(page, page)
        dest = f"{RESOURCE}/{directory}"
        for name in names:
            add(f"webui/{page}/{name}", f"{dest}/{name}")
        if page in ("downloads", "history", "extensions", "settings"):
            add("webui/shared/library.css", f"{dest}/library.css")
        if page in ("downloads", "history"):
            add("webui/shared/library.js", f"{dest}/library.js")
    return files


def new_file_patch(name, data):
    line_count = data.count(b"\n")
    header = (f"diff --git a/{name} b/{name}\nnew file mode 100644\n"
              f"--- /dev/null\n+++ b/{name}\n@@ -0,0 +1,{line_count} @@\n")
    return header.encode() + b"".join(b"+" + line + b"\n"
                                      for line in data.split(b"\n")[:-1])


def changes(credit_source=None):
    payload = b"".join(read_source("patches/" + name) for name in SPEC["patches"])
    paths = re.findall(rb"^diff --git a/(\S+) b/\1$", payload, re.M)
    names = [path.decode("ascii") for path in paths]
    extra = overlay(credit_source)
    if len(names) != len(set(names)) or set(names).intersection(extra):
        raise ValueError("补丁和新增文件的路径有重叠。")
    payload += b"".join(new_file_patch(p, data) for p, data in extra.items())
    stats = git(ROOT, "apply", "--numstat", "-z", data=payload)
    actual = [item.split(b"\t", 2)[2].decode("ascii")
              for item in stats.split(b"\0") if item]
    if actual != names + list(extra):
        raise ValueError("补丁文件清单与 Git 解析结果不同。")
    return names, extra, payload


def fingerprint(files):
    digest = hashlib.sha256()
    for name, data in sorted(files.items()):
        digest.update(name.encode() + b"\0" + hashlib.sha256(data).digest())
    return digest.hexdigest()


def state(src, names, extra):
    def read_existing(paths):
        result = {}
        for name in paths:
            path = checked_path(src, name)
            if path.exists():
                result[name] = path.read_bytes()
        return result

    digest = fingerprint(read_existing(names))
    installed = read_existing(extra)
    if digest == SPEC["source_sha256"] and not installed:
        return "clean"
    if digest == SPEC["patched_sha256"] and installed == extra:
        return "ready"
    raise ValueError("目标文件与基线或完整成品不一致，请检查本地改动、换行符和新增文件。")


def prepare(src, apply):
    top = git(src, "rev-parse", "--show-toplevel").decode().strip()
    if Path(top).resolve() != src:
        raise ValueError("请指定 Chromium 的 src 根目录。")
    if git(src, "rev-parse", "HEAD").decode().strip() != SPEC["commit"]:
        raise ValueError(f"需要 Chromium {SPEC['tag']} 对应的提交 {SPEC['commit']}。")
    version = dict(line.split("=", 1) for line in
                   checked_path(src, "chrome/VERSION").read_text("utf-8").splitlines())
    if ".".join(version[k] for k in ("MAJOR", "MINOR", "BUILD", "PATCH")) != SPEC["tag"]:
        raise ValueError("chrome/VERSION 与选定的基线不一致。")
    names, extra, payload = changes(chromium_credits(src))
    if state(src, names, extra) == "ready":
        print("当前工作树已包含这份完整的浏览器源码。")
        return
    options = ["apply", "--whitespace=nowarn"]
    git(src, *options, "--check", data=payload)
    print(f"检查通过，涉及 {len(names)} 个补丁路径和 {len(extra)} 个新增文件。")
    if apply:
        git(src, *options, data=payload)
        if state(src, names, extra) != "ready":
            raise ValueError("应用后文件校验失败。")
        print("浏览器源码已就绪。")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--check", action="store_true", help="只检查基线和补丁")
    mode.add_argument("--apply", action="store_true", help="检查后写入指定的 Chromium 工作树")
    parser.add_argument("src", type=Path)
    args = parser.parse_args()
    try:
        prepare(args.src.resolve(strict=True), args.apply)
    except (OSError, ValueError, KeyError) as exc:
        sys.exit(f"准备源码时遇到问题：{exc}")


if __name__ == "__main__":
    main()
