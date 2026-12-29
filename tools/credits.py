"""Render a standalone, searchable copy of Chromium's generated credits."""

import argparse
from html import escape
from html.parser import HTMLParser
from pathlib import Path
from urllib.parse import urlsplit

ROOT = Path(__file__).resolve().parents[1]
NOTICES = (
    ("Chromium", "https://source.chromium.org/chromium", "Chromium.txt"),
    ("Lucide 0.468.0", "https://lucide.dev/", "Lucide.txt"),
    ("Feather 4.29.2", "https://feathericons.com/", "Feather.txt"),
)


class Credits(HTMLParser):
    """Read the .product entries from about_credits_entry.tmpl."""

    def __init__(self):
        super().__init__()
        self.items = []
        self.depth = 0
        self.field = None

    def handle_starttag(self, tag, attrs):
        props = dict(attrs)
        classes = props.get("class", "").split()
        if tag == "div" and "product" in classes:
            if self.depth:
                raise ValueError("组件条目的嵌套格式异常。")
            self.row = {"name": "", "url": "", "license": ""}
            self.depth = 1
        elif self.depth:
            if tag == "div":
                self.depth += 1
            elif tag == "span" and "title" in classes:
                self.field = "name"
            elif tag == "a":
                self.row["url"] = props.get("href", "")
            elif tag == "pre":
                self.field = "license"

    def handle_data(self, text):
        if self.depth and self.field:
            self.row[self.field] += text

    def handle_endtag(self, tag):
        if not self.depth:
            return
        if tag in ("pre", "span"):
            self.field = None
        if tag == "div":
            self.depth -= 1
            if not self.depth:
                if not self.row["name"].strip() or not self.row["license"].strip():
                    raise ValueError("有组件缺少名称或许可正文。")
                self.items.append(self.row)


def article(name, url, license):
    link = ""
    try:
        parsed = urlsplit(url)
        if (parsed.scheme in ("http", "https") and parsed.hostname
                and not parsed.username and not parsed.password):
            link = (f'<a href="{escape(url)}" target="_blank" '
                    'rel="noopener noreferrer">项目主页</a>')
    except ValueError:
        pass
    return (f"<article><strong>{escape(name)}</strong>{link}"
            "<details><summary>查看许可证</summary>"
            f"<pre>{escape(license)}</pre></details></article>")


def render(source):
    parser = Credits()
    parser.feed(source)
    parser.close()
    if parser.depth or not parser.items:
        raise ValueError("未读到完整组件清单，请检查 generate_about_credits 构建选项。")
    css = (ROOT / "webui/shared/library.css").read_text(encoding="utf-8")
    result = [
        '<!doctype html><html lang="zh-CN"><head><meta charset="utf-8">',
        '<meta name="viewport" content="width=device-width">',
        '<title>华助浏览器 · 开源软件声明</title>',
        f'<style>{css}\nbody {{overflow: auto; height: auto}}</style></head>',
        '<body><main class="legal-page"><h1>开源软件声明</h1>',
        '<p>感谢参与华助浏览器和上游项目的开发者。'
        '<a href="https://source.chromium.org/chromium">查看 Chromium 源码</a></p>',
    ]
    for name, url, filename in NOTICES:
        data = (ROOT / "licenses" / filename).read_text(encoding="utf-8")
        result.append(article(name, url, data))
    result.append("<h2>Chromium 组件</h2>")
    result.extend(article(**row) for row in parser.items)
    result.append("</main></body></html>\n")
    return "\n".join(result)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path, help="构建生成的 about_credits.html")
    cli.add_argument("output", type=Path, help="新建的 HTML 文件")
    args = cli.parse_args()
    try:
        page = render(args.source.read_text(encoding="utf-8"))
        with args.output.open("x", encoding="utf-8", newline="\n") as out:
            out.write(page)
    except (ValueError, OSError) as exc:
        cli.error(str(exc))


if __name__ == "__main__":
    main()
