"""Render the complete optional HA Markdown card using captured and synthetic inputs."""

import unittest
from pathlib import Path

import yaml
from jinja2 import StrictUndefined
from jinja2.sandbox import ImmutableSandboxedEnvironment

CARD = Path(__file__).resolve().parents[1] / "examples/home-assistant/cc-ease-card.yaml"


class CCEaseCardTests(unittest.TestCase):
    """Use the exact card YAML, with only HA's states() lookup replaced."""

    @classmethod
    def setUpClass(cls):
        cls.card = yaml.safe_load(CARD.read_text(encoding="utf-8"))
        cls.template = ImmutableSandboxedEnvironment(
            undefined=StrictUndefined,
        ).from_string(cls.card["content"])

    def render(self, value):
        """Check that the configured entity is the only one read."""
        self.assertEqual(self.card["type"], "markdown")
        self.assertEqual(len(self.card["entity_id"]), 1)

        def states(entity):
            self.assertEqual(entity, self.card["entity_id"][0])
            return value

        return self.template.render(config=self.card, states=states)

    def test_controller_samples(self):
        """Photos/reported transitions in issue 113; no UART framing inferred."""
        samples = {
            "820EE666075B000000E0": ("Sun 14:47", "Level 2", "AUTO"),
            "886e87066f5b000000e0": ("Tue 17:19", "Level 2", "FILTER"),
            "887687066D06000000E0": ("Tue 17:15", "Level 1", "MANUAL", "FILTER"),
            "887687067D06000000E0": ("Tue 17:16",),
            "8876870607065B5BBFF7": ("Tue 17:17", "22.0 °C", "Bypass"),
            "8876870607065B5BBFF5": ("Tue 17:17", "22.0 °C"),
            "8816875B0606000000A0": ("Tue 17:21", "Exhaust"),
            "8816875B060600000060": ("Tue 17:21", "Supply"),
            "8816875B0606000000E0": ("Supply", "Exhaust"),
            "880E875B7D5B000000E0": ("Tue 17:26", "Level 2", "AUTO"),
            "8813CF6D6F4F000000E0": ("Tue 23:59",),
            "9010BF3F3F4F000000E0": ("Wed 0:00",),
            "880EFF665B4F000078E0": ("Tue 18:42", "Level 3", "Boost timer"),
        }
        for raw, labels in samples.items():
            with self.subTest(raw=raw):
                result = self.render(raw)
                self.assertIn(f"`{raw.upper()}`", result)
                for label in labels:
                    self.assertIn(label, result)
        self.assertNotIn("Bypass", self.render("8876870607065B5BBFF5"))
        self.assertNotIn("Supply", self.render("8816875B0606000000A0"))
        self.assertNotIn("Exhaust", self.render("8816875B060600000060"))
        self.assertNotIn("### t", self.render("880EFF665B4F000078E0"))

    def test_unknowns_and_synthetic_unit(self):
        """Fahrenheit is a constructed counterpart, not a hardware observation."""
        self.assertIn("22.0 °F", self.render("8876870607065B5BBFEF"))
        self.assertIn("22.0 °?", self.render("8876870607065B5BBFE1"))
        self.assertIn("Level ?", self.render("8816875B0601000000E0"))
        self.assertIn("InR", self.render("00000000000654500000"))
        for raw in ("unknown", "unavailable", "", "0123456789abcdef012", "0" * 21,
                    "<svg onload='oops'>!", "0" * 19 + " "):
            with self.subTest(raw=raw):
                self.assertEqual(self.render(raw), "No valid display frame available.")
