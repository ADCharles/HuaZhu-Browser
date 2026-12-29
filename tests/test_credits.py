import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from tools.credits import render


def entry(url, text):
    return f"""<div class="product">
        <span class="title">Example &amp; Co.</span>
        <span class="homepage"><a href="{url}">homepage</a></span>
        <div class="license"><pre>{text}</pre></div></div>"""


class CreditsTest(unittest.TestCase):
    def test_preserve_text_and_duplicate_names(self):
        body = render(entry("https://example.org/", "First\n&lt;name&gt;") +
                      entry("data:,sample", "Second &amp; third"))
        self.assertEqual(body.count("Example &amp; Co."), 2)
        self.assertIn('href="https://example.org/"', body)
        self.assertNotIn("data:,sample", body)
        self.assertIn("<pre>First\n&lt;name&gt;</pre>", body)
        self.assertIn("Second &amp; third", body)
        for notice in ("The Chromium Authors", "Lucide Contributors", "Cole Bemis"):
            self.assertIn(notice, body)

    def test_reject_sample_or_truncated_page(self):
        for source in ("<html>sample</html>", entry("", ""), entry("", "Text")[:-6]):
            with self.assertRaises(ValueError):
                render(source)


if __name__ == "__main__":
    unittest.main()
