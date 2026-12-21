"""Validate the standalone CC Ease sensor through ESPHome's real entry point."""

import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parents[1]


class CcEaseRxTests(unittest.TestCase):
    """The feature is opt-in and accepts a dedicated 9600 8N1 RX-only UART."""

    def run_config(self, **uart_settings):
        """Validate an isolated copy of the exact ESP32 test fixture."""
        config = yaml.safe_load((ROOT / "tests/ccease-rx.yaml").read_text())
        config["external_components"][0]["source"]["path"] = str(ROOT / "components")
        config["uart"].update(uart_settings)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "display.yaml"
            path.write_text(yaml.safe_dump(config))
            return subprocess.run(
                [sys.executable, "-m", "esphome", "config", str(path)], cwd=directory,
                capture_output=True, text=True, timeout=60, check=False,
            )

    def test_receive_only_9600_8n1(self):
        """The standalone sensor does not require the active ComfoAir component."""
        result = self.run_config()
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        loaded = yaml.safe_load(result.stdout)
        self.assertNotIn("comfoair", loaded)
        self.assertNotIn("tx_pin", loaded["uart"][0])
        self.assertEqual(loaded["text_sensor"][0]["platform"], "cc_ease_display")

    def test_rejects_transmit_or_wrong_framing(self):
        """Wrong bus settings fail with the expected ESPHome validation error."""
        for overrides, message in (
            ({"tx_pin": "GPIO17"}, "requires a receive-only UART"),
            ({"flow_control_pin": "GPIO17"}, "requires a receive-only UART"),
            ({"debug": {"dummy_receiver": True}}, "turn off dummy_receiver"),
            ({"baud_rate": 19200}, "requires baud rate 9600"),
            ({"data_bits": 7}, "requires 8 data bits"),
            ({"parity": "EVEN"}, "requires parity NONE"),
            ({"stop_bits": 2}, "requires 1 stop bits"),
        ):
            with self.subTest(**overrides):
                result = self.run_config(**overrides)
                self.assertNotEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertIn(message, result.stdout + result.stderr)
