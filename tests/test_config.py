"""Exercise validation and code generation through the real ESPHome CLI."""

import re
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parents[1]
# Public YAML keys, intentionally not inferred from the implementation. A
# misspelling or removal must fail instead of silently vanishing from the fixture.
MEASUREMENTS = """
response_age intake_fan_speed exhaust_fan_speed intake_fan_speed_rpm exhaust_fan_speed_rpm
ventilation_level outside_air_temperature supply_air_temperature return_air_temperature
exhaust_air_temperature heat_recovery_efficiency supply_air_efficiency
enthalpy_temperature ewt_temperature reheating_temperature
kitchen_hood_temperature return_air_level supply_air_level bypass_valve bypass_factor bypass_step
bypass_correction bypass_open_hours motor_current_bypass motor_current_preheating preheating_hours
level0_hours level1_hours level2_hours level3_hours frost_protection_hours frost_protection_minutes
filter_hours bathroom_switch_on_delay_minutes bathroom_switch_off_delay_minutes
l1_switch_off_delay_minutes boost_ventilation_minutes filter_warning_weeks
rf_high_time_short_minutes rf_high_time_long_minutes extractor_hood_switch_off_delay_minutes
""".split()
FAN_NUMBERS = [
    f"{side}_air_level_{speed}"
    for side in ("return", "supply")
    for speed in ("absent", "low", "medium", "high")
]
DEVICE_STATES = """
connected bypass_present enthalpy_present ewt_present options_present fireplace_present
kitchen_hood_present postheating_present postheating_pwm_mode_present preheating_present
bypass_valve_open preheating_state preheating_active summer_mode supply_fan_active
frost_protection_active filter_status_full type size filter_status error_status
frost_protection_level preheating_valve component_version cc_ease_display cc_ease_display_raw size_select sync_fan_levels
bootloader_version firmware_version connector_board_version cc_ease_version cc_luxe_version
last_error second_last_error third_last_error
filter_reset error_reset
l1_switch_input l2_switch_input bathroom_switch_input kitchen_hood_switch_input
external_filter_input heat_recovery_input bathroom_switch_2_input
""".split() + [f"p{bit}_active" for bit in (*range(10, 20), *range(90, 98))]
ALL_ENTITIES = {key: {"name": key} for key in (*MEASUREMENTS, *FAN_NUMBERS, *DEVICE_STATES)}


class ConfigTests(unittest.TestCase):
    """Validate optional entities and the UART contract."""

    @staticmethod
    def add_proxy(config, proxy):
        """Add a second UART (uart_proxy) and set proxy_uart.

        None values in proxy remove keys. The key "use" sets proxy_uart directly.
        """
        proxy_uart = {"id": "uart_proxy", "tx_pin": "GPIO17", "rx_pin": "GPIO18", "baud_rate": 9600}
        for key, value in proxy.items():
            if key == "use":
                continue
            if value is None:
                proxy_uart.pop(key, None)
            else:
                proxy_uart[key] = value
        config["uart"] = [config["uart"], proxy_uart]
        config["comfoair"]["proxy_uart"] = proxy.get("use", "uart_proxy")

    def run_config(self, *, uart=None, proxy=None, entities=None, remove=(), generate=False):
        """Run an isolated config, optionally returning its generated C++.

        Keys in remove are deleted from the comfoair block.
        """
        config = yaml.safe_load((ROOT / "tests/minimal.yaml").read_text())
        config["external_components"][0]["source"]["path"] = str(ROOT / "components")
        if uart:
            for key, value in uart.items():
                if value is None:
                    config["uart"].pop(key, None)
                else:
                    config["uart"][key] = value
        if proxy is not None:
            self.add_proxy(config, proxy)
        if entities:
            config["comfoair"].update(entities)
        for key in remove:
            config["comfoair"].pop(key, None)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "test.yaml"
            path.write_text(yaml.safe_dump(config))
            command = [sys.executable, "-m", "esphome"]
            command += ["compile", "--only-generate"] if generate else ["config"]
            result = subprocess.run(
                command + [str(path)], cwd=directory, capture_output=True,
                text=True, check=False, timeout=60,
            )
            generated = ""
            if generate and result.returncode == 0:
                build_dir = path.parent / ".esphome/build/comfoair-minimal"
                generated = (build_dir / "src/main.cpp").read_text()
            return result, generated

    def validated_climate(self, **settings):
        """Return the normalized YAML shown by ESPHome's real validator."""
        result, _ = self.run_config(**settings)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        return yaml.safe_load(result.stdout)["comfoair"]

    def assert_rejection(self, diagnostic, **settings):
        """Make sure the intended validation rejects the config, not an earlier error."""
        result, _ = self.run_config(**settings)
        output = result.stdout + result.stderr
        self.assertNotEqual(result.returncode, 0, output)
        self.assertIn(diagnostic, output)
        return output

    def test_minimal_has_no_implicit_installer_entity(self):
        """Issue #97: no select in the validated YAML or host entity registry."""
        validated = self.validated_climate()
        self.assertEqual(validated["name"], "ComfoAir")
        self.assertFalse(validated.get("internal", False))
        self.assertFalse(set(validated) & ALL_ENTITIES.keys())

    def test_cc_ease_sensors_are_independent_and_opt_in(self):
        """Neither creates a service or requires a proxy in existing configurations."""
        keys = ("cc_ease_display", "cc_ease_display_raw")
        for enabled in ((), keys[:1], keys[1:], keys):
            with self.subTest(enabled=enabled):
                result, generated = self.run_config(
                    entities={key: {"name": key} for key in enabled}, generate=True,
                )
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                for key in keys:
                    self.assertEqual(f"set_{key}(" in generated, key in enabled)

    def test_component_version_is_opt_in_diagnostic(self):
        """The version text sensor must be exposed only when requested."""
        result, generated = self.run_config(generate=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertNotIn("set_component_version(", generated)
        name = "ComfoAir Component Version"
        version = self.validated_climate(entities={"component_version": {"name": name}})
        self.assertEqual(version["component_version"]["name"], name)
        self.assertEqual(version["component_version"]["entity_category"], "diagnostic")
        self.assertFalse(version["component_version"].get("disabled_by_default", False))

    def test_readonly_diagnostics_are_opt_in(self):
        """Unit versions/history are optional and preserve existing entities."""
        keys = (
            "bootloader_version", "firmware_version", "connector_board_version",
            "cc_ease_version", "cc_luxe_version", "last_error",
            "second_last_error", "third_last_error",
        )
        result, generated = self.run_config(generate=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        for key in keys:
            self.assertNotIn(f"set_{key}(", generated)
        # Passive history is legal without an existing fault/filter entity.
        validated = self.validated_climate(entities={key: {"name": key} for key in keys})
        for key in keys:
            with self.subTest(key=key):
                self.assertEqual(validated[key]["entity_category"], "diagnostic")
                self.assertFalse(validated[key].get("disabled_by_default", False))

    def test_id_only_climate_is_internal(self):
        """An ID-only climate is valid but must not be exposed as a named entity."""
        validated = self.validated_climate(remove=("name",))
        self.assertEqual(validated["id"], "comfoair_id")
        self.assertTrue(validated["internal"])

    def test_climate_temperature_source(self):
        """Only return and supply air are accepted, with return air as the default."""
        for entities, expected in (
            ({}, "false"),
            ({"climate_temperature_source": "return_air"}, "false"),
            ({"climate_temperature_source": "supply_air"}, "true"),
        ):
            with self.subTest(entities=entities):
                result, generated = self.run_config(entities=entities, generate=True)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertIn(f"set_climate_use_supply_air({expected})", generated)
                self.assertNotIn("set_supply_air_temperature(", generated)
                self.assertNotIn("set_return_air_temperature(", generated)

    def test_unknown_climate_temperature_source_is_rejected(self):
        """Avoid silently choosing the default for an unsupported temperature source."""
        self.assert_rejection(
            "climate_temperature_source", entities={"climate_temperature_source": "outside_air"}
        )

    def test_digital_input_diagnostics_are_individually_optional(self):
        """A configured input does not implicitly register other input entities."""
        result, generated = self.run_config(
            entities={"l1_switch_input": {"name": "Switch L1"}}, generate=True
        )
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("set_l1_switch_input(", generated)
        for key in (
            "l2_switch_input", "bathroom_switch_input", "kitchen_hood_switch_input",
            "external_filter_input", "heat_recovery_input", "bathroom_switch_2_input",
        ):
            self.assertNotIn(f"set_{key}(", generated)
        validated = self.validated_climate(entities={"l1_switch_input": {"name": "Switch L1"}})
        self.assertEqual(validated["l1_switch_input"]["entity_category"], "diagnostic")

    def test_explicit_size_select(self):
        """Existing named and ID-only selects still generate code."""
        for select in ({"name": "Unit size"}, {"id": "unit_size"}):
            with self.subTest(select=select):
                result, generated = self.run_config(entities={"size_select": select}, generate=True)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertRegex(generated, r"\bcomfoair_id->set_size_select\(")
                validated = self.validated_climate(entities={"size_select": select})["size_select"]
                self.assertTrue(validated["disabled_by_default"])
                self.assertEqual(validated.get("internal", False), "id" in select)
                self.assertEqual(validated["name"], select.get("name", select.get("id")))

    def test_all_public_entities_are_bound_to_the_component(self):
        """The actual generator must wire every public entity to the component."""
        result, generated = self.run_config(entities=ALL_ENTITIES, generate=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        setters = set(re.findall(r"\bcomfoair_id->set_(\w+)\(", generated))
        self.assertFalse(ALL_ENTITIES.keys() - setters, ALL_ENTITIES.keys() - setters)

    def test_entity_metadata_is_compatible_with_home_assistant(self):
        """Units, icons, classes, and number limits are public contracts."""
        validated = self.validated_climate(entities=ALL_ENTITIES)
        counters = {
            "level0_hours",
            "level1_hours",
            "level2_hours",
            "level3_hours",
            "bypass_open_hours",
            "preheating_hours",
            "frost_protection_hours",
            "filter_hours",
        }
        for key in MEASUREMENTS:
            with self.subTest(state_class=key):
                expected = "total_increasing" if key in counters else "measurement"
                self.assertEqual(validated[key]["state_class"], expected)
        # Durations and binary states use HA device classes; units are unchanged.
        device_classes = {
            **{key: "duration" for key in counters},
            "response_age": "duration",
            "frost_protection_minutes": "duration",
            "bathroom_switch_on_delay_minutes": "duration",
            "boost_ventilation_minutes": "duration",
            "bypass_valve_open": "opening",
            "filter_status_full": "problem",
            "supply_fan_active": "running",
            "frost_protection_active": "cold",
            "preheating_state": "heat",
            "preheating_active": "heat",
        }
        for key, device_class in device_classes.items():
            with self.subTest(device_class=key):
                self.assertEqual(validated[key].get("device_class"), device_class)
        for key in counters:
            self.assertEqual(validated[key]["unit_of_measurement"], "h")
        for key in ("heat_recovery_efficiency", "supply_air_efficiency"):
            self.assertEqual(validated[key]["unit_of_measurement"], "%")
            self.assertEqual(validated[key]["accuracy_decimals"], 1)
            self.assertEqual(validated[key]["entity_category"], "diagnostic")
        # Entities without a device class icon get an mdi icon by default.
        for key in (
            "intake_fan_speed",
            "bypass_valve",
            "filter_status",
            "error_status",
            "summer_mode",
            "p10_active",
            "bypass_present",
            "filter_warning_weeks",
        ):
            with self.subTest(icon=key):
                self.assertTrue(validated[key].get("icon", "").startswith("mdi:"))
        self.assertEqual(validated["icon"], "mdi:hvac")
        for key in FAN_NUMBERS:
            self.assertNotIn("initial_value", validated[key])
            self.assertEqual(validated[key]["entity_category"], "config")
            self.assertTrue(validated[key]["disabled_by_default"])
            self.assertEqual(validated[key]["min_value"], 15)
            self.assertEqual(validated[key]["max_value"], 95)
            self.assertEqual(validated[key]["step"], 1)
            self.assertEqual(validated[key]["unit_of_measurement"], "%")
        # Home Assistant has no device class for these values. A wrong class
        # gives a warning and, for volume, a unit conversion.
        units = {
            "intake_fan_speed": "%",
            "exhaust_fan_speed": "%",
            "intake_fan_speed_rpm": "RPM",
            "exhaust_fan_speed_rpm": "RPM",
            "return_air_level": "%",
            "supply_air_level": "%",
            "bypass_valve": "%",
            "bypass_factor": None,
            "bypass_step": None,
            "bypass_correction": None,
            "motor_current_bypass": None,
            "motor_current_preheating": None,
            "filter_warning_weeks": "w",
        }
        for key, unit in units.items():
            with self.subTest(sensor=key):
                self.assertFalse(validated[key].get("device_class"))
                self.assertEqual(validated[key].get("unit_of_measurement"), unit)

    def test_fan_limits_reject_bad_calibrations(self):
        """Reject unsupported limits and the formerly ignored initial_value."""
        cases = (
            ({"min_value": 0}, "at least 15"),
            ({"max_value": 100}, "at most 95"),
            ({"step": 0.5}, "step"),
            ({"min_value": 70, "max_value": 35}, "min_value must be less than max_value"),
            ({"initial_value": 50}, "initial_value"),
        )
        for options, diagnostic in cases:
            with self.subTest(options=options):
                output = self.assert_rejection(
                    diagnostic, entities={"return_air_level_low": {"name": "Low", **options}}
                )
                self.assertIn("return_air_level_low", output)

    def test_fan_limits_accept_valid_narrower_bounds(self):
        """A valid custom range is preserved rather than silently defaulted."""
        options = {"min_value": 18, "max_value": 92, "step": 2}
        validated = self.validated_climate(
            entities={"supply_air_level_medium": {"name": "Med", **options}}
        )
        number = validated["supply_air_level_medium"]
        self.assertEqual({key: number[key] for key in options}, options)

    def test_invalid_uart(self):
        """Invalid UART settings fail before compilation with useful errors."""
        cases = [
            ({"baud_rate": 19200}, "requires baud rate 9600"),
            ({"data_bits": 7}, "requires 8 data bits"),
            ({"parity": "EVEN"}, "requires parity NONE"),
            ({"stop_bits": 2}, "requires 1 stop bits"),
            ({"rx_pin": None}, "declare a rx_pin"),
            ({"tx_pin": None}, "declare a tx_pin"),
        ]
        for uart, message in cases:
            with self.subTest(uart=uart):
                self.assert_rejection(message, uart=uart)

    def test_proxy_uart(self):
        """A valid second UART generates the proxy setter."""
        result, generated = self.run_config(proxy={}, generate=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertRegex(generated, r"\bcomfoair_id->set_proxy_uart_component\(uart_proxy\)")

    def test_invalid_proxy_uart(self):
        """The display UART needs 9600 8N1 with RX and TX, on its own UART."""
        cases = [
            ({"baud_rate": 115200}, "requires baud rate 9600"),
            ({"data_bits": 7}, "requires 8 data bits"),
            ({"parity": "EVEN"}, "requires parity NONE"),
            ({"stop_bits": 2}, "requires 1 stop bits"),
            ({"rx_pin": None}, "declare a rx_pin"),
            ({"tx_pin": None}, "declare a tx_pin"),
            ({"use": "uart_bus"}, "proxy_uart must use a different UART than uart_id"),
        ]
        for proxy, message in cases:
            with self.subTest(proxy=proxy):
                output = self.assert_rejection(message, proxy=proxy)
                if "use" not in proxy:
                    self.assertIn("comfoair proxy_uart", output)


if __name__ == "__main__":
    unittest.main()
