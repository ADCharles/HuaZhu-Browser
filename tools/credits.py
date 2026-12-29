"""Render local license disclosures for settings and standalone HTML."""

import argparse
from html import escape
from html.parser import HTMLParser
from pathlib import Path
from urllib.parse import urlsplit

ROOT = Path(__file__).resolve().parents[1]
CHROMIUM_SOURCE = "https://source.chromium.org/chromium"
NOTICES = (
    ("Chromium", CHROMIUM_SOURCE, "Chromium.txt", "BSD 3-Clause"),
    ("Lucide 0.468.0", "https://lucide.dev/", "Lucide.txt", "ISC"),
    ("Feather 4.29.2", "https://feathericons.com/", "Feather.txt", "MIT"),
)


class Credits(HTMLParser):
    """Read the .product entries from about_credits_entry.tmpl."""

    def __init__(self):
        super().__init__()
        self.items = []
        self.depth = 0
        self.field = None
        self.document_open = False

    def handle_starttag(self, tag, attrs):
        if tag == "html":
            self.document_open = True
        props = dict(attrs)
        classes = (props.get("class") or "").split()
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
                self.row["url"] = props.get("href") or ""
            elif tag == "pre":
                self.field = "license"

    def handle_data(self, text):
        if self.depth and self.field:
            self.row[self.field] += text

    def handle_endtag(self, tag):
        if tag == "html":
            self.document_open = False
        if not self.depth:
            return
        if (tag, self.field) in (("pre", "license"), ("span", "name")):
            self.field = None
        if tag == "div":
            if self.field:
                raise ValueError("组件标题或许可正文未闭合。")
            self.depth -= 1
            if not self.depth:
                if not self.row["name"].strip() or not self.row["license"].strip():
                    raise ValueError("有组件缺少名称或许可正文。")
                self.items.append(self.row)


def text(value):
    # WebUI expands $i18n{...} expressions before the HTML parser runs.
    return escape(value).replace("$", "&#36;")


def article(name, url, license, kind=""):
    link = ""
    try:
        parsed = urlsplit(url)
        if (parsed.scheme in ("http", "https") and parsed.hostname
                and parsed.username is None and parsed.password is None
                and "\\" not in url and not any(c.isspace() or ord(c) < 32 for c in url)):
            label = "查看源码" if url == CHROMIUM_SOURCE else "项目主页"
            link = (f'<a href="{text(url)}" target="_blank" '
                    f'rel="noopener noreferrer">{label}</a>')
    except ValueError:
        pass
    badge = f"<span>{text(kind)}</span>" if kind else ""
    return (f'<details class="license-entry"><summary><strong>{text(name)}</strong>'
            f"{badge}</summary>{link}<pre>{text(license)}</pre></details>")


def disclosures(source=None, *, expanded=False):
    """The checkout-independent overlay includes the three bundled licenses."""
    entries = []
    for name, url, filename, kind in NOTICES:
        data = (ROOT / "licenses" / filename).read_text(encoding="utf-8")
        if not data.strip():
            raise ValueError(f"许可正文为空 {filename}")
        entries.append(article(name, url, data, kind))
    if source is not None:
        parser = Credits()
        parser.feed(source)
        parser.close()
        if parser.document_open or parser.depth or not parser.items or "\0" in source:
            raise ValueError("未读到完整组件清单，请检查生成的许可文件。")
        state = " open" if expanded else ""
        entries.append(f'<details class="license-group"{state}>'
                       f'<summary>第三方组件声明（{len(parser.items)} 项）</summary>')
        entries.extend(article(**row) for row in parser.items)
        entries.append("</details>")
    return "\n".join(entries)


def render(source):
    css = (ROOT / "webui/shared/library.css").read_text(encoding="utf-8")
    return "\n".join([
        '<!doctype html><html lang="zh-CN"><head><meta charset="utf-8">',
        '<meta name="viewport" content="width=device-width, initial-scale=1">',
        '<title>华助浏览器 · 开源软件声明</title>',
        f'<style>{css}</style></head>',
        '<body><main class="legal-page"><h1>开源软件声明</h1>',
        disclosures(source, expanded=True),
        "</main></body></html>\n",
    ])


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
