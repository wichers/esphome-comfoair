"""Exercise the local release gate without tags, remotes, or publishing."""

import contextlib
import io
import runpy
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / ".github/scripts/check_release.py"


class ReleaseTests(unittest.TestCase):
    """Validate real release metadata and check specific rejection reasons."""

    def run_previous_gate(self, previous, *, missing=False):
        """Use the real gate but replace the one read-only Git lookup."""
        run = runpy.run_path(str(SCRIPT))["main"]
        stdout, stderr = io.StringIO(), io.StringIO()
        response = subprocess.CompletedProcess([], 0, stdout=f"{previous}\n")
        with (
            patch.object(sys, "argv", [str(SCRIPT), "--previous-ref", "before"]),
            patch("subprocess.run", return_value=response) as git,
            contextlib.redirect_stdout(stdout), contextlib.redirect_stderr(stderr),
        ):
            if missing:
                git.side_effect = subprocess.CalledProcessError(1, "git")
                with self.assertRaises(SystemExit) as raised:
                    run()
                self.assertEqual(raised.exception.code, 2)
            else:
                run()
            git.assert_called_once_with(
                ["git", "show", "before:VERSION"], cwd=ROOT,
                capture_output=True, text=True, check=True,
            )
        return stdout.getvalue(), stderr.getvalue()

    def test_unchanged_version_creates_no_release(self):
        """The previous and current version being equal must produce no tag."""
        version = (ROOT / "VERSION").read_text().strip()
        self.assertEqual(self.run_previous_gate(version), ("", ""))

    def test_changed_version_prints_exactly_one_validated_tag(self):
        """Release output is safe to consume in CI without trimming other output."""
        version = (ROOT / "VERSION").read_text().strip()
        previous = "1.0.0" if version == "0.0.0" else "0.0.0"
        self.assertEqual(self.run_previous_gate(previous), (f"v{version}\n", ""))

    def test_broken_previous_reference_fails_without_a_tag(self):
        """A failed Git check is not equivalent to a changed version."""
        output, error = self.run_previous_gate("", missing=True)
        self.assertEqual(output, "")
        self.assertIn("returned non-zero exit status", error)

    def test_release_cli_requires_the_declared_stable_version(self):
        """The real CLI accepts only the version declared in this checkout."""
        version = (ROOT / "VERSION").read_text().strip()
        cases = {
            version: None,
            "0.0.0" if version != "0.0.0" else "1.0.0": "must match VERSION",
            f"v{version}": "without the v prefix",
            "1.0.0;echo bad": "without the v prefix",
            "01.0.0": "without the v prefix",
        }
        for requested, diagnostic in cases.items():
            with self.subTest(requested=requested):
                result = subprocess.run(
                    [sys.executable, str(SCRIPT), requested], capture_output=True,
                    text=True, check=False, timeout=15,
                )
                self.assertEqual(result.returncode, 0 if diagnostic is None else 2, result.stderr)
                self.assertEqual(result.stdout, f"v{version}\n" if diagnostic is None else "")
                if diagnostic is not None:
                    self.assertIn(diagnostic, result.stderr)

    def test_every_public_version_copy_is_checked(self):
        """A stale example, component version, changelog, or release note must fail."""
        versions = {
            "VERSION": "1.2.3\n",
            "comfoair.yaml": (
                'esphome:\n  project:\n    version: "1.2.3"\n'
                "external_components:\n  - source:\n      type: git\n      ref: v1.2.3\n"
            ),
            "components/comfoair/comfoair.h": (
                'static constexpr char COMFOAIR_COMPONENT_VERSION[] = "1.2.3";\n'
            ),
            "CHANGELOG.md": "## [1.2.3]\n",
            "RELEASE_NOTES.md": "# v1.2.3\n",
        }
        with tempfile.TemporaryDirectory() as directory:
            fixture = Path(directory)
            script = fixture / SCRIPT.relative_to(ROOT)
            script.parent.mkdir(parents=True)
            script.write_bytes(SCRIPT.read_bytes())
            for name, content in versions.items():
                path = fixture / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(content)
            check = runpy.run_path(str(script))["check_release"]
            self.assertEqual(check("1.2.3"), "v1.2.3")
            for name, diagnostic in (
                ("comfoair.yaml", "project version and component ref"),
                ("components/comfoair/comfoair.h", "component version"),
                ("CHANGELOG.md", "CHANGELOG.md"),
                ("RELEASE_NOTES.md", "RELEASE_NOTES.md"),
            ):
                with self.subTest(name=name):
                    path = fixture / name
                    path.write_text(versions[name].replace("1.2.3", "1.2.2"))
                    with self.assertRaisesRegex(ValueError, diagnostic):
                        check("1.2.3")
                    path.write_text(versions[name])

            # A matching log or comment is not a valid compiled version source.
            header = fixture / "components/comfoair/comfoair.h"
            declaration = versions["components/comfoair/comfoair.h"]
            for source in (
                f"// {declaration}",
                declaration + declaration,
                declaration.replace("1.2.3", "1.2.3-dev"),
                'ESP_LOGCONFIG(TAG, "Component version: 1.2.3");\n',
            ):
                with self.subTest(compiled_declaration=source):
                    header.write_text(source)
                    with self.assertRaisesRegex(ValueError, "compiled component version"):
                        check("1.2.3")
