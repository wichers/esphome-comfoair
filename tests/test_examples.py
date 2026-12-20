"""Validate the shipped installation examples using the real local component."""

import base64
import re
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parents[1]
# These two shipped examples advertise a usable optional second UART.
PROXY_EXAMPLES = ("comfoair.yaml", "comfoair_esp32_ap.yaml")
OTHER_EXAMPLES = ("comfoair_esp32-s3-devkitc-1.yaml", "comfoair_esp32_wemos_d1_mini32.yaml")


class ExampleTests(unittest.TestCase):
    """Use synthetic credentials and never load installation secrets or contact devices."""

    def validate_example(self, filename, *, proxy=False):
        """Rewrite only the component source and documented commented-out proxy block."""
        source = (ROOT / filename).read_text()
        source, replacements = re.subn(
            r"(?m)^      type: git\n      url: [^\n]+\n      ref: [^\n]+",
            f"      type: local\n      path: {ROOT / 'components'}", source,
        )
        self.assertEqual(replacements, 1, "Example must test local sources, not a released ref")
        if proxy:
            source, uncommented = re.subn(
                r"(?m)^  # (- id: uart_proxy|  (?:baud_rate|tx_pin|rx_pin):.*"
                r"|proxy_uart: uart_proxy)$",
                r"  \1", source,
            )
            self.assertEqual(uncommented, 5, "Check the documented proxy wiring lines")
        names = set(re.findall(r"!secret (\w+)", source))
        secrets = {name: f"test-{name}" for name in sorted(names)}
        secrets["comfoair_api_encryption_key"] = base64.b64encode(bytes(range(32))).decode("ascii")
        secrets["mqtt_host"] = "192.0.2.1"
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / filename
            path.write_text(source)
            (path.parent / "secrets.yaml").write_text(yaml.safe_dump(secrets))
            result = subprocess.run(
                [sys.executable, "-m", "esphome", "config", str(path)], cwd=directory,
                capture_output=True, text=True, check=False, timeout=60,
            )
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            # ESPHome preserves !secret tags in its output. BaseLoader keeps
            # those scalar references opaque; only string IDs are compared.
            validated = yaml.load(result.stdout, Loader=yaml.BaseLoader)
            self.assertEqual(validated["external_components"][0]["source"]["type"], "local")
            climate = validated["comfoair"]
            if proxy:
                self.assertEqual(climate["proxy_uart"], "uart_proxy")
                self.assertNotEqual(climate["uart_id"], climate["proxy_uart"])
            else:
                self.assertNotIn("proxy_uart", climate)

    def test_examples_work_out_of_the_box(self):
        """The known examples exist, and newly added examples are validated too."""
        found = {path.name for path in ROOT.glob("comfoair*.yaml")}
        known = set(PROXY_EXAMPLES + OTHER_EXAMPLES)
        self.assertFalse(known - found, known - found)
        for filename in sorted(found):
            with self.subTest(filename=filename):
                self.validate_example(filename)

    def test_documented_proxy_setup_is_valid(self):
        """Optional wiring is actually enabled and correctly connected in the fixture."""
        for filename in PROXY_EXAMPLES:
            with self.subTest(filename=filename):
                self.validate_example(filename, proxy=True)
