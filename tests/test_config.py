"""Exercise validation and code generation through the real ESPHome CLI."""

import subprocess
import sys
import tempfile
import unittest
from importlib import import_module
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parents[1]
# components/ is an ESPHome namespace directory, not an installed Python package.
helper_comfoair = import_module("components.comfoair").helper_comfoair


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
                command + [str(path)], capture_output=True, text=True, check=False
            )
            generated = ""
            if generate and result.returncode == 0:
                source = Path(directory) / ".esphome/build/comfoair-minimal/src/main.cpp"
                generated = source.read_text()
            return result, generated

    def test_minimal_without_size_select(self):
        """Issue #97: an omitted select must not create an entity."""
        result, generated = self.run_config(generate=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertNotIn("set_size_select", generated)

    def test_climate_name(self):
        """ESPHome's entity registration names the climate; no custom setter remains."""
        result, generated = self.run_config(generate=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

        # Older ESPHome registers the climate at runtime; newer codegen uses a
        # static climate list. Both must expose this component under its given name.
        if "esphome::Application::configure_climate(" in generated:
            self.assertRegex(
                generated,
                r"esphome::Application::configure_climate\(comfoair_id, "
                r'ESPHOME_PSTR\("ComfoAir"\),',
            )
            self.assertRegex(
                generated,
                r"APP_CLIMATE_LIST[^;\n]*= \{[^;\n]*comfoair__comfoair_id__pstorage",
            )
        else:
            self.assertRegex(
                generated,
                r"App\.register_climate\(comfoair_id, "
                r'(?:"ComfoAir"|ESPHOME_PSTR\("ComfoAir"\)), '
                r"1682560679,",
            )
        self.assertNotIn("set_name(", generated)

        # Like other entities, the climate may be ID-only (internal).
        result, _ = self.run_config(remove=("name",))
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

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

        result, _ = self.run_config(entities={"climate_temperature_source": "outside_air"})
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("climate_temperature_source", result.stdout + result.stderr)

    def test_explicit_size_select(self):
        """Existing named and ID-only selects still generate code."""
        for select in ({"name": "Unit size"}, {"id": "unit_size"}):
            with self.subTest(select=select):
                result, generated = self.run_config(entities={"size_select": select}, generate=True)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertIn("set_size_select", generated)

    def test_all_entities(self):
        """Every supported entity must validate and keep its codegen setter."""
        entities = {key: {"name": key} for keys in helper_comfoair.values() for key in keys}
        result, generated = self.run_config(entities=entities, generate=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        for key in entities:
            self.assertIn(f"set_{key}(", generated)
        result, _ = self.run_config(entities=entities)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        validated = yaml.safe_load(result.stdout)["comfoair"]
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
        for key in helper_comfoair["sensor"]:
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
        for key in helper_comfoair["number"]:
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

    def test_fan_limits(self):
        """Reject unsupported limits and the formerly ignored initial_value."""
        for options in (
            {"min_value": 0},
            {"max_value": 100},
            {"step": 0.5},
            {"min_value": 70, "max_value": 35},
            {"initial_value": 50},
        ):
            with self.subTest(options=options):
                result, _ = self.run_config(
                    entities={"return_air_level_low": {"name": "Low", **options}}
                )
                self.assertNotEqual(result.returncode, 0, result.stdout + result.stderr)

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
                result, _ = self.run_config(uart=uart)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(message, result.stdout + result.stderr)

    def test_proxy_uart(self):
        """A valid second UART generates the proxy setter."""
        result, generated = self.run_config(proxy={}, generate=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("set_proxy_uart_component(", generated)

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
                result, _ = self.run_config(proxy=proxy)
                output = result.stdout + result.stderr
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(message, output)
                if "use" not in proxy:
                    self.assertIn("comfoair proxy_uart", output)


if __name__ == "__main__":
    unittest.main()
