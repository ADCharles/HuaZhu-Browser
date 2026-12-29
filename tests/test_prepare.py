import re
from html import unescape
import sys
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from tools import prepare
from verify_upstream import verify_context


class SourceTest(unittest.TestCase):
    def test_series(self):
        names, extra, data = prepare.changes()
        self.assertEqual(len(names), 227)
        self.assertEqual(len(extra), 36)
        for path in names + list(extra):
            prepare.checked_path(prepare.ROOT, path)
        self.assertEqual(len(names) + len(extra), data.count(b"diff --git a/"))
        self.assertIn(b'flags += [ "HUAZHU_BROWSER=$is_huazhu_browser" ]', data)
        self.assertIn(b'//chrome/browser/ui/huazhu:browser_window_factory', data)

    def test_git_checks_new_files(self):
        names, extra, data = prepare.changes()
        pieces = re.split(rb"(?m)(?=^diff --git )", data)[1:]
        additions = [name for name, piece in zip(names + list(extra), pieces, strict=True)
                     if b"\n--- /dev/null\n" in piece]
        self.assertEqual(len(additions), 45)
        prepare.git(prepare.ROOT, "apply", "--check", "--whitespace=nowarn",
                    *("--include=" + name for name in additions), data=data)

    def test_overlay_routes(self):
        files = prepare.overlay()
        self.assertIn("chrome/browser/ui/huazhu/browser_toolbar.cc", files)
        self.assertIn("chrome/browser/ui/webui/signin/huazhu_profile_picker_ui.cc", files)
        self.assertFalse(any(name.endswith(".js") for name in files))
        for page in ["downloads", "history"]:
            directory = f"{prepare.RESOURCE}/{page}"
            self.assertTrue(files[f"{directory}/library.ts"].startswith(b"// @ts-nocheck\n"))
            self.assertIn(b"'./library.js'", files[f"{directory}/huazhu_{page}_bridge.ts"])
        for path, contents in files.items():
            self.assertEqual(contents, verify_context(
                path, b"", prepare.new_file_patch(path, contents)))

    def test_paths(self):
        for name in ("../file", "a/../file", "/file", "a/.git/config",
                     "a\\b", "a//b", "a/b:c", "a/./b"):
            with self.subTest(name=name), self.assertRaises(ValueError):
                prepare.checked_path(prepare.ROOT, name)

    def test_conflict_and_idempotence(self):
        path = "native/BUILD.gn"
        extra = "native/browser_page_view.h"
        raw = (prepare.ROOT / path).read_bytes()
        header = (prepare.ROOT / extra).read_bytes()
        absent = {"native/missing.h": b"example\n"}
        with patch.dict(prepare.SPEC, source_sha256=prepare.fingerprint({path: raw}),
                        patched_sha256=prepare.fingerprint({})):
            self.assertEqual(prepare.state(prepare.ROOT, [path], absent), "clean")
            with self.assertRaises(ValueError):
                prepare.state(prepare.ROOT, [path], {extra: header})
            self.assertEqual(prepare.state(prepare.ROOT, [], {extra: header}), "ready")
            with self.assertRaises(ValueError):
                prepare.state(prepare.ROOT, [], {extra: header + b"\n"})
            with self.assertRaises(ValueError):
                prepare.state(prepare.ROOT, [extra], absent)

    def test_context_and_offsets(self):
        data = b"@@ -1,2 +1,3 @@\n a\n-b\n+c\n+d\n@@ -4 +5 @@\n-f\n+g\n"
        self.assertEqual(verify_context("file", b"a\nb\ne\nf\n", data),
                         b"a\nc\nd\ne\ng\n")
        with self.assertRaises(ValueError):
            verify_context("file", b"x\nb\ne\nf\n", data)
        with self.assertRaises(ValueError):
            verify_context("file", b"a\nb\ne\nf\n", data.replace(b"+5", b"+4"))

    def test_version(self):
        version = (prepare.ROOT / "VERSION").read_text().strip()
        self.assertEqual(version, "1.0.1")
        page = prepare.read_source("webui/settings/huazhu_settings.html").decode()
        self.assertIn(f"华助浏览器 {version}", page)
        about = page.split('<section id="about">')[1].split("</section>")[0]
        self.assertNotRegex(about, r"(?i)chrome:|chrome\b|chromium|内核|版本信息")
        self.assertIn("<summary>开源软件声明</summary>", about)

    def test_local_licenses_are_part_of_the_settings_resource(self):
        source = """<!doctype html><html><head><link href="chrome://example/style.css"></head>
          <body><div class="product"><span class="title">示例组件</span>
          <span class="homepage"><a href="https://example.org/">homepage</a></span>
          <div class="license"><pre>甲 &amp; 乙\n&lt;保留原文&gt;</pre></div></div>
          </body></html>"""
        names, extra, payload = prepare.changes(source)
        path = f"{prepare.RESOURCE}/settings/huazhu_settings.html"
        page = extra[path].decode()
        self.assertNotIn("<!-- huazhu-licenses -->", page)
        self.assertNotRegex(page, r'(?i)href\s*=\s*["\']chrome:')
        self.assertIn('<template shadowrootmode="open">', page)
        self.assertEqual(page.count('<details class="license-entry">'), 4)
        self.assertIn("第三方组件声明（1 项）", page)
        self.assertIn("示例组件", page)
        self.assertIn("甲 &amp; 乙\n&lt;保留原文&gt;", page)
        for name in ("Chromium", "Lucide", "Feather"):
            original = (prepare.ROOT / "licenses" / f"{name}.txt").read_text("utf-8")
            self.assertIn(original, unescape(page))
        self.assertIn('href="https://source.chromium.org/chromium"', page)
        self.assertEqual(set(extra), set(prepare.overlay()))
        pieces = re.split(rb"(?m)(?=^diff --git )", payload)[1:]
        piece = pieces[(names + list(extra)).index(path)]
        self.assertEqual(verify_context(path, b"", piece), extra[path])
        for broken in ("", source[:-6]):
            with self.assertRaises(ValueError):
                prepare.overlay(broken)

    def test_preparation_always_uses_the_checkout_licenses(self):
        spec = prepare.SPEC
        version = "\n".join(f"{k}={v}" for k, v in zip(
            ("MAJOR", "MINOR", "BUILD", "PATCH"), spec["tag"].split("."), strict=True))
        for apply in (False, True):
            with (self.subTest(apply=apply),
                  patch.object(prepare, "git", side_effect=[
                      str(prepare.ROOT).encode(), spec["commit"].encode()]),
                  patch.object(prepare, "checked_path") as checked,
                  patch.object(prepare, "chromium_credits", return_value="entries") as collect,
                  patch.object(prepare, "changes", return_value=([], {}, b"")) as changes,
                  patch.object(prepare, "state", return_value="ready"),
                  patch("builtins.print")):
                checked.return_value.read_text.return_value = version
                prepare.prepare(prepare.ROOT, apply)
                collect.assert_called_once_with(prepare.ROOT)
                changes.assert_called_once_with("entries")

    def test_credits_generator_failure_aborts_and_cleans_its_output(self):
        with (patch.object(prepare.tempfile, "NamedTemporaryFile") as temp,
              patch.object(prepare.subprocess, "run") as run,
              patch.object(Path, "unlink", autospec=True) as unlink):
            temp.return_value.__enter__.return_value.name = "credits-fixture.html"
            run.return_value.returncode = 1
            with self.assertRaisesRegex(ValueError, "许可生成失败"):
                prepare.chromium_credits(prepare.ROOT)
            command = run.call_args.args[0]
            self.assertEqual(command[-3:], ["credits", "--target-os=win", "credits-fixture.html"])
            self.assertEqual(run.call_args.kwargs["cwd"], prepare.ROOT)
            unlink.assert_called_once_with(Path("credits-fixture.html"), missing_ok=True)


if __name__ == "__main__":
    unittest.main()
