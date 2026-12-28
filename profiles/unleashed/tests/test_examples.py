"""Check the four levels in examples/, loaded the way the README shows it."""

import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from importlib import import_module
from pathlib import Path

import yaml
from esphome.const import __version__ as ESPHOME_VERSION
from test_config import ALL_ENTITIES

ROOT = Path(__file__).resolve().parents[1]
URL = "https://github.com/wichers/esphome-comfoair"
LEVELS = ("easy", "advanced", "installer", "developer")
KINDS = {key: kind for kind, keys in ALL_ENTITIES.items() for key in keys}
CONTROLS = {key for key, kind in KINDS.items() if "sensor" not in kind}
# All other controls are disabled in Home Assistant until somebody enables them.
ENABLED = {
    "read_all_data",
    "boost_ventilation",
    "filter_reset",
    "error_reset",
    "frame_log",
    "frame_catalogue",
}
DEVICE = "esphome:\n  name: test\nesp32:\n  board: esp32dev\nlogger:\n"


class Loader(yaml.SafeLoader):  # pylint: disable=too-many-ancestors
    """Read a level alone, without the files it includes."""


Loader.add_constructor("!include", lambda _, node: node.value)


def yaml_with(page, text):
    """The only YAML on this page that contains the text."""
    blocks = re.findall(r"```yaml\n(.*?)```", (ROOT / page).read_text(), re.DOTALL)
    (block,) = [block for block in blocks if text in block]
    return block


def section(title):
    """A section of doc/entities.md."""
    return (ROOT / "doc/entities.md").read_text().split(f"\n## {title}\n")[1].split("\n## ")[0]


class LevelTests(unittest.TestCase):
    """What each level contains, and that it can be loaded."""

    @classmethod
    def setUpClass(cls):
        cls.files = {
            level: yaml.load((ROOT / f"examples/{level}.yaml").read_text(), Loader)
            for level in LEVELS
        }
        cls.options = {
            level: file["comfoair"].keys() - {"name", "uart_id"}
            for level, file in cls.files.items()
        }

    def test_contents(self):
        """Each level includes the one before. Every option is in one level or left out."""
        for before, level in zip(LEVELS, LEVELS[1:]):
            self.assertEqual(self.files[level]["packages"], {before: f"{before}.yaml"})
        self.assertEqual(self.options["easy"] & CONTROLS, {"read_all_data"})
        names = [key for level in LEVELS for key in self.options[level]]
        self.assertEqual(len(names), len(set(names)), "an option is in two levels")
        others = re.findall(
            r"^\| `(\w+)", section("Options without a value of their own"), re.MULTILINE
        )
        reasons = re.findall(
            r"^- (.*?):\s", section("What no level contains"), re.MULTILINE | re.DOTALL
        )
        left_out = re.findall(r"`(\w+)`", " ".join(reasons))
        self.assertEqual(sorted([*names, *left_out]), sorted([*KINDS, *others]))
        schema = {str(key) for key in import_module("components.comfoair").CONFIG_SCHEMA.schema}
        self.assertLessEqual(set(others), schema)

    def test_load(self):
        """The YAML of the pages loads each level from a copy of this repository."""
        lines = yaml_with("REFERENCE.md", URL)
        self.assertEqual(list(yaml.safe_load(lines)), ["substitutions", "packages"])
        cases = {level: lines.replace("/easy.yaml", f"/{level}.yaml") for level in LEVELS}
        cases["changed"] = lines + yaml_with("REFERENCE.md", "!remove")
        cases["own"] = yaml_with("doc/questions.md", URL)
        ref = re.search(r"ref: (\S+)", lines)[1]
        with tempfile.TemporaryDirectory() as directory:
            repository = Path(directory) / "repository"
            (repository / "profiles/unleashed").mkdir(parents=True)
            for folder in ("components", "examples"):
                shutil.copytree(ROOT / folder, repository / "profiles/unleashed" / folder)
            user = ("-c", "user.name=test", "-c", "user.email=test@example.com")
            for command in (
                ("init", "-q", "-b", ref),
                ("add", "."),
                (*user, "-c", "commit.gpgsign=false", "commit", "-qm", "test"),
            ):
                subprocess.run(["git", "-C", repository, *command], check=True)
            environment = {
                **os.environ,
                "GIT_CONFIG_COUNT": "1",
                "GIT_CONFIG_KEY_0": f"url.{repository.as_uri()}.insteadOf",
                "GIT_CONFIG_VALUE_0": URL,
            }
            path = Path(directory) / "devices/test.yaml"
            path.parent.mkdir()
            for case, source in cases.items():
                with self.subTest(case=case):
                    path.write_text(DEVICE + source)
                    result = subprocess.run(
                        [sys.executable, "-m", "esphome", "config", str(path)],
                        capture_output=True,
                        text=True,
                        check=False,
                        env=environment,
                    )
                    output = result.stdout + result.stderr
                    if case != "own" and ESPHOME_VERSION.startswith("2026.8."):
                        self.assertIn("too old to use this package", output)
                        continue
                    self.assertEqual(result.returncode, 0, output)
                    self.check_loaded(case, yaml.safe_load(result.stdout)["comfoair"])

    def check_loaded(self, case, config):
        """Each level brings everything of those before, and only a few controls are enabled."""
        loaded = config.keys() & KINDS
        if case in LEVELS:
            levels = LEVELS[: LEVELS.index(case) + 1]
            self.assertEqual(loaded, set().union(*(self.options[level] for level in levels)))
        elif case == "changed":
            expected = (self.options["easy"] | {"filter_hours"}) - {"fireplace_present"}
            self.assertEqual(loaded, expected)
            self.assertEqual(config["outside_air_temperature"]["name"], "Garden")
        enabled = {key for key in loaded & CONTROLS if not config[key]["disabled_by_default"]}
        self.assertLessEqual(enabled, ENABLED)


if __name__ == "__main__":
    unittest.main()
