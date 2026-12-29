import json
import os
import subprocess
import unittest
from pathlib import Path


@unittest.skipUnless(os.getenv("HUAZHU_BROWSER_BINARY"), "Set HUAZHU_BROWSER_BINARY to a built executable")
class BrowserCommands(unittest.TestCase):
    def invoke(self, *args):
        binary = Path(os.environ["HUAZHU_BROWSER_BINARY"]).resolve(strict=True)
        return subprocess.run([binary, *args], timeout=12, capture_output=True, check=False)

    def test_capabilities(self):
        result = self.invoke("--huazhu-api=v1.capabilities")
        self.assertEqual(result.returncode, 0, result.stderr)
        info = json.loads(result.stdout)
        self.assertEqual(info["protocol"], "huazhu-browser")
        self.assertEqual(info["version"], 1)
        self.assertCountEqual(info["actions"], ["open", "capabilities"])
        self.assertCountEqual(info["schemes"], ["https", "http"])

    def test_invalid_request(self):
        for args in [
            ("v2.open",), ("v1.open",), ("v1.capabilities", "--", "https://example.org"),
            ("v1.open", "--", "file:///example"),
            ("v1.open", "--", "huazhu://settings/"),
            ("v1.open", "--", "https://user:invalid@example.org/"),
            ("v1.open", "--", "https://example.org", "https://example.org"),
        ]:
            with self.subTest(args=args):
                result = self.invoke("--huazhu-api=" + args[0], *args[1:])
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(result.stdout, b"")
