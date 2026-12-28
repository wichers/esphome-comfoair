"""The imported reference is not a second release; pins resolve through upstream."""
import re
import unittest
from pathlib import Path

PROFILE = Path(__file__).resolve().parents[1]
UPSTREAM = PROFILE.parents[1]


class ReleaseIntegrationTests(unittest.TestCase):
    """There is no second publishing mechanism in the integration snapshot."""

    def test_one_release_owner(self):
        """Keep a single publication workflow, independent of the historical fork tag."""
        self.assertFalse((PROFILE / ".github/workflows").exists())
        self.assertTrue((UPSTREAM / ".github/workflows/release.yml").is_file())
        self.assertTrue((UPSTREAM / ".github/scripts/check_release.py").is_file())
        self.assertEqual((PROFILE / "VERSION").read_text().strip(), "1.0.0")

    def test_reviewed_source_refs(self):
        """Guide and manual components must not download around our write/recorder gates."""
        for page in ("REFERENCE.md", "doc/questions.md"):
            with self.subTest(page=page):
                source = (PROFILE / page).read_text()
                urls = re.findall(r"^\s*url: (\S+)", source, re.MULTILINE)
                self.assertEqual(urls, ["https://github.com/wichers/esphome-comfoair"])
                self.assertIn("ref: YOUR_REVIEWED_COMMIT", source)
