import re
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
        self.assertEqual(len(names), 218)
        self.assertEqual(len(extra), 33)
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
        self.assertEqual(len(additions), 42)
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
        self.assertIn(f"Chromium {prepare.SPEC['tag']}", page)


if __name__ == "__main__":
    unittest.main()
