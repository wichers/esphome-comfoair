"""Exercise validation and code generation through the real ESPHome CLI."""

import re
import subprocess
import sys
import tempfile
import unittest
from importlib import import_module
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parents[1]
# components/ is an ESPHome namespace directory, not an installed Python package.
comfoair = import_module("components.comfoair")
helper_comfoair = comfoair.helper_comfoair
ALL_ENTITIES = {
    kind: [*keys, *comfoair.ACCESSORIES.get(kind, ())] for kind, keys in helper_comfoair.items()
}
ALL_ENTITIES["button"] += comfoair.KEY_BUTTONS


def select_names(generated):
    """The names of the options of the only select in the generated code."""
    table = re.search(  # The second form is that of ESPHome 2026.8.
        r"(?:select_options\w*\[\] PROGMEM = |traits\.set_options\()\{(.*?)\}",
        generated,
        re.S,
    )
    return re.findall(r'"([^"]*)"', table[1])


class ConfigTests(unittest.TestCase):
    """Validate optional entities and the UART contract."""

    @staticmethod
    def add_uart(config, option, changes):
        """Add a second UART (uart_second) and set proxy_uart or tap_uart to it.

        None values in changes remove keys. The key "use" sets the option directly.
        """
        second = {"id": "uart_second", "tx_pin": "GPIO17", "rx_pin": "GPIO18", "baud_rate": 9600}
        for key, value in changes.items():
            if key == "use":
                continue
            if value is None:
                second.pop(key, None)
            else:
                second[key] = value
        config["uart"] = [config["uart"], second]
        config["comfoair"][option] = changes.get("use", "uart_second")

    def run_config(self, *, uart=None, second=None, entities=None, remove=(), generate=False):
        """Run an isolated config, optionally returning its generated C++ and defines.

        second is a tuple of arguments for add_uart. Keys in remove are deleted
        from the comfoair block.
        """
        config = yaml.safe_load((ROOT / "tests/minimal.yaml").read_text())
        config["external_components"][0]["source"]["path"] = str(ROOT / "components")
        if uart:
            for key, value in uart.items():
                if value is None:
                    config["uart"].pop(key, None)
                else:
                    config["uart"][key] = value
        if second is not None:
            self.add_uart(config, *second)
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
                source = Path(directory) / ".esphome/build/comfoair-minimal/src"
                generated = (source / "main.cpp").read_text()
                generated += (source / "esphome/core/defines.h").read_text()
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

        # Preserve the entity name and object ID across ESPHome versions.
        self.assertRegex(
            generated,
            r"(?:App\.register|Application::configure)_climate\(comfoair_id, "
            r'(?:"ComfoAir"|ESPHOME_PSTR\("ComfoAir"\)), '
            r"(?:1682560679|2504156199UL),",
        )
        self.assertNotIn("set_name(", generated)

        # Like other entities, the climate may be ID-only (internal).
        result, _ = self.run_config(remove=("name",))
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_climate_temperature_source(self):
        """Only return and supply air are accepted, with supply air as the default."""
        for entities, expected in (
            ({}, "true"),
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

    def test_temperature_smoothing(self):
        """T1-T4 get a one-minute mean unless the YAML sets filters."""
        temps = ("outside", "supply", "return", "exhaust")
        entities = {f"{name}_air_temperature": {"name": name} for name in temps}
        result, generated = self.run_config(entities=entities, generate=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertEqual(generated.count("ThrottleAverageFilter(60000)"), 4)

        entities = {name: {**value, "filters": []} for name, value in entities.items()}
        entities["supply_air_temperature"]["filters"] = [{"offset": 1.0}]
        result, generated = self.run_config(entities=entities, generate=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertNotIn("ThrottleAverageFilter", generated)
        self.assertRegex(generated, "OffsetFilter|ApplyFilter")

    def test_climate_absent_and_off_mode(self):
        """Absent keeps Quiet and Off stays hidden unless configured."""
        result, generated = self.run_config(generate=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("set_climate_off_mode(false)", generated)
        self.assertNotIn("set_absent_fan_mode_name(", generated)

        entities = {"climate_absent_fan_mode": "Away", "climate_off_mode": True}
        result, generated = self.run_config(entities=entities, generate=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("set_climate_off_mode(true)", generated)
        self.assertRegex(generated, r'set_absent_fan_mode_name\((?:ESPHOME_PSTR\()?"Away"')

        result, _ = self.run_config(entities={"climate_absent_fan_mode": ""})
        self.assertNotEqual(result.returncode, 0)
        result, _ = self.run_config(entities={"climate_absent_fan_mode": "Low"})
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Low is the name of a standard fan mode", result.stdout + result.stderr)

    def test_climate_fan_presets(self):
        """The fans as presets are optional and need three names of their own."""
        _, generated = self.run_config(generate=True)
        self.assertNotIn("set_climate_fan_presets(", generated)
        labels = comfoair.SELECT_OPTIONS["balance_select"]
        german = {"both": "Beide", "supply_only": "Nur Zuluft", "exhaust_only": "Nur Abluft"}
        for names, expected in (
            ({}, labels),
            (german, list(german.values())),
            ({"both": "Beide"}, ["Beide", *labels[1:]]),
        ):
            with self.subTest(names=names):
                result, generated = self.run_config(
                    entities={"climate_fan_presets": names}, generate=True
                )
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                call = generated.split("set_climate_fan_presets(")[1].split(");")[0]
                self.assertEqual([part.split('"')[1] for part in call.split(", ")], expected)
        for names, message in (
            ({"both": "Lüfter", "supply_only": "Lüfter"}, "must differ"),
            ({"both": "Supply only"}, "must differ"),
            ({"both": "Boost"}, "standard preset"),
            ({"exhaust_only": "none"}, "standard preset"),
            ({"supply_only": ""}, "supply_only"),
            ({"all": "Alle"}, "all"),
        ):
            with self.subTest(names=names):
                result, _ = self.run_config(entities={"climate_fan_presets": names})
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(message, result.stdout + result.stderr)

    def test_select_option_names(self):
        """The fans and the frost protection level can have names of their own."""
        for key, own in (
            (
                "balance_select",
                {"both": "Zu-/Abluft", "supply_only": "Nur Zuluft", "exhaust_only": "Nur Abluft"},
            ),
            (
                "frost_protection_select",
                {"guaranteed": "Garantiert", "high": "Hoch", "nominal": "Nom", "economy": "Eco"},
            ),
            ("analog_input_2_mode", {"control": "Steuern", "regulate": "Regeln"}),
        ):
            labels, options = comfoair.SELECT_OPTIONS[key], list(own)
            for names, expected in (
                (own, list(own.values())),
                ({options[1]: "Neu"}, [labels[0], "Neu", *labels[2:]]),
            ):
                with self.subTest(key=key, names=names):
                    result, generated = self.run_config(
                        entities={key: {"name": "S", "options": names}}, generate=True
                    )
                    self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                    self.assertEqual(select_names(generated), expected)
            for names, message in (
                ({options[0]: labels[1]}, "must differ"),
                ({options[1]: ""}, options[1]),
                ({"all": "Alle"}, "all"),
            ):
                with self.subTest(key=key, names=names):
                    result, _ = self.run_config(entities={key: {"name": "S", "options": names}})
                    self.assertNotEqual(result.returncode, 0)
                    self.assertIn(message, result.stdout + result.stderr)
        # So can all others but these two, whose names the component knows itself.
        self.assertEqual(
            set(comfoair.SELECT_OPTIONS) - set(comfoair.OPTION_KEYS), {"size_select", "frame_log"}
        )
        for key, options in comfoair.OPTION_KEYS.items():
            self.assertEqual(len(options), len(comfoair.SELECT_OPTIONS[key]))
        result, _ = self.run_config(entities={"size_select": {"name": "S", "options": {}}})
        self.assertNotEqual(result.returncode, 0)

    def test_explicit_size_select(self):
        """Existing named and ID-only selects still generate code."""
        for select in ({"name": "Unit size"}, {"id": "unit_size"}):
            with self.subTest(select=select):
                result, generated = self.run_config(entities={"size_select": select}, generate=True)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertIn("set_size_select", generated)

    def test_all_entities(self):
        """Every supported entity must validate and keep its codegen setter."""
        entities = {key: {"name": key} for keys in ALL_ENTITIES.values() for key in keys}
        entities["settings_reset_password"]["password"] = "Not a real one"
        tap = ("tap_uart", {"tx_pin": None})  # Some values come from the wall panel only.
        result, generated = self.run_config(entities=entities, second=tap, generate=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        for keys in helper_comfoair.values():
            for key in keys:
                self.assertIn(f"set_{key}(", generated)
        for keys in comfoair.ACCESSORIES.values():
            for key in keys:
                self.assertRegex(generated, rf"set_accessory\(comfoair::\w+::{key.upper()}, ")
        self.assertEqual(generated.count("add_key_button("), len(comfoair.KEY_BUTTONS))
        result, _ = self.run_config(entities=entities, second=tap)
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
        for key in ALL_ENTITIES["sensor"]:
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
            "analog_input_1_voltage": "voltage",
            "enthalpy_humidity": "humidity",
            "enthalpy_timer": "duration",
            "cooling_outlet_temperature": "temperature",
            "ewt_low_temperature": "temperature",
            "panel_room_temperature": "temperature",
            "error_active": "problem",
            "external_filter_full": "problem",
            "combiflow_filter_full": "problem",
            "sensor_demand_active": "running",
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
        self.check_settings(validated)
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
            "analog_input_1": "%",
            "analog_input_4_exhaust_demand": "%",
            "postheating_power": None,
            "cooling_status": None,
            "running_level": None,
            "filter_weeks_remaining": "w",
            "combiflow_exhaust_level": "%",
        }
        for key, unit in units.items():
            with self.subTest(sensor=key):
                self.assertFalse(validated[key].get("device_class"))
                self.assertEqual(validated[key].get("unit_of_measurement"), unit)

    def check_settings(self, validated):
        """Writable settings default to the unit's limits and stay hidden until enabled."""
        # Fan levels default to the unit's limits per level (P30..P37).
        fan_limits = {"absent": (0, 97), "low": (16, 98), "medium": (17, 99), "high": (18, 100)}
        # Settings default to the unit's limits from the installer manual.
        setting_limits = {
            "bathroom_switch_on_delay": (0, 15, 1, "min"),
            "bathroom_switch_off_delay": (0, 120, 1, "min"),
            "l1_switch_off_delay": (0, 120, 1, "min"),
            "boost_ventilation_time": (0, 120, 1, "min"),
            "filter_warning_interval": (10, 26, 1, "w"),
            "rf_high_time_short": (1, 20, 1, "min"),
            "rf_high_time_long": (1, 120, 1, "min"),
            "extractor_hood_switch_off_delay": (0, 180, 1, "min"),
            "comfort_temperature_number": (12, 28, 0.5, "°C"),
            "ewt_low_temperature": (0, 15, 1, "°C"),
            "ewt_high_temperature": (10, 25, 1, "°C"),
            "ewt_speed_up": (0, 99, 1, "%"),
            "kitchen_hood_speed_up": (0, 99, 1, "%"),
            "postheating_target_temperature": (5, 40, 1, "°C"),
        }
        for name in comfoair.SIGNAL_INPUTS:
            setting_limits[f"{name}_minimum"] = (0, 99, 1, "%")
            setting_limits[f"{name}_maximum"] = (0, 100, 1, "%")
            setting_limits[f"{name}_setpoint"] = (0, 100, 1, "%")
        for key in ALL_ENTITIES["number"]:
            with self.subTest(number=key):
                self.assertNotIn("initial_value", validated[key])
                self.assertEqual(validated[key]["entity_category"], "config")
                self.assertTrue(validated[key]["disabled_by_default"])
                if key in setting_limits:
                    low, high, step, unit = setting_limits[key]
                else:
                    low, high = fan_limits[key.rsplit("_", 1)[1]]
                    step, unit = 1, "%"
                self.assertEqual(validated[key]["min_value"], low)
                self.assertEqual(validated[key]["max_value"], high)
                self.assertEqual(validated[key]["step"], step)
                self.assertEqual(validated[key]["unit_of_measurement"], unit)
        # Installer settings are hidden until enabled and never restored by the ESP.
        daily = ("boost_ventilation", "balance_select")
        for key in ALL_ENTITIES["switch"] + ALL_ENTITIES["select"]:
            with self.subTest(setting=key):
                if key in daily:
                    self.assertFalse(validated[key].get("entity_category"))
                    self.assertFalse(validated[key]["disabled_by_default"])
                    continue
                self.assertEqual(validated[key]["entity_category"], "config")
                # The frame log writes nothing to the unit.
                self.assertEqual(validated[key]["disabled_by_default"], key != "frame_log")
        for key in ALL_ENTITIES["switch"]:
            self.assertEqual(validated[key]["restore_mode"], "DISABLED")
        self.assertTrue(validated["settings_reset"]["disabled_by_default"])
        self.assertTrue(validated["self_test"]["disabled_by_default"])
        self.assertTrue(validated["settings_reset_password"]["disabled_by_default"])
        self.assertEqual(validated["settings_reset_password"]["mode"], "PASSWORD")
        for key in comfoair.KEY_BUTTONS:
            self.assertEqual(validated[key]["entity_category"], "config")
            self.assertTrue(validated[key]["disabled_by_default"])
        self.assertEqual(validated["efficiency_min_temperature_difference"], 5.0)

    def test_fan_limits(self):
        """Reject unsupported limits and the formerly ignored initial_value."""
        for options in (
            {"min_value": 0},
            {"min_value": 15},
            {"max_value": 99},
            {"step": 0.5},
            {"min_value": 70, "max_value": 35},
            {"initial_value": 50},
        ):
            with self.subTest(options=options):
                result, _ = self.run_config(
                    entities={"return_air_level_low": {"name": "Low", **options}}
                )
                self.assertNotEqual(result.returncode, 0, result.stdout + result.stderr)
        # Absent may stop a fan (0); high may run at 100 %. Old limits stay valid.
        for key, options in (
            ("supply_air_level_absent", {"min_value": 0, "max_value": 97}),
            ("return_air_level_high", {"min_value": 18, "max_value": 100}),
            ("return_air_level_medium", {"min_value": 17, "max_value": 95}),
            ("supply_air_level_absent", {"min_value": 15, "max_value": 95}),
        ):
            with self.subTest(key=key, options=options):
                result, _ = self.run_config(entities={key: {"name": key, **options}})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_setting_limits(self):
        """Writable settings stay inside the unit's limits."""
        for key, options in (
            ("bathroom_switch_on_delay", {"max_value": 16}),
            ("filter_warning_interval", {"min_value": 9}),
            ("bathroom_switch_off_delay", {"min_value": 0.5}),
            ("rf_high_time_short", {"min_value": 0}),
            ("comfort_temperature_number", {"max_value": 30}),
            ("comfort_temperature_number", {"step": 0.3}),
            ("boost_ventilation_time", {"min_value": 60, "max_value": 30}),
            ("analog_input_1_minimum", {"max_value": 100}),
            ("ewt_high_temperature", {"min_value": 9}),
            ("postheating_target_temperature", {"step": 0.5}),
        ):
            with self.subTest(key=key, options=options):
                result, _ = self.run_config(entities={key: {"name": key, **options}})
                self.assertNotEqual(result.returncode, 0, result.stdout + result.stderr)
        result, _ = self.run_config(entities={"efficiency_min_temperature_difference": 0.5})
        self.assertNotEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_select_options(self):
        """Each select gets its own options, in the order of the values in C++."""
        options = {
            "size_select": "Large, Small",
            "type_select": "Left, Right",
            "enthalpy_select": "Absent, Present, Present without sensor",
            "ewt_select": "Absent, Regulated, Unregulated, Unregulated (ComfoAir 180)",
            "frame_log": "Disabled, Changes, All frames",
            "balance_select": "Supply and exhaust, Supply only, Exhaust only",
            "frost_protection_select": "Guaranteed, High, Nominal, Economy",
            "rs232_mode_select": "Panel, PC only, PC master, PC log mode",
        }
        # The accessories take the option with index 1 as a set bit, or as the value 1.
        accessories = {"priority_select": "Analog inputs, Weekly program"}
        for name in comfoair.SIGNAL_INPUTS:
            accessories[f"{name}_mode"] = "Control, Regulate"
            accessories[f"{name}_direction"] = "Positive, Negative"
        options = {key: labels.split(", ") for key, labels in options.items()}
        accessories = {key: labels.split(", ") for key, labels in accessories.items()}
        self.assertEqual(comfoair.SELECT_OPTIONS, options | accessories)
        self.assertEqual(sorted(helper_comfoair["select"]), sorted(options))
        self.assertEqual(sorted(comfoair.ACCESSORIES["select"]), sorted(accessories))
        entities = {key: {"name": key} for key in options | accessories}
        result, generated = self.run_config(entities=entities, generate=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        for labels in accessories.values():
            for label in labels:
                self.assertIn(f'"{label}"', generated)
        header = (ROOT / "components/comfoair/comfoair.h").read_text()
        for key, labels in options.items():
            with self.subTest(select=key):
                for label in labels:
                    self.assertIn(f'"{label}"', generated)
                if key == "size_select":  # Published by name; the others by index.
                    continue
                self.assertRegex(
                    header,
                    rf"COMFOAIR_CONTROL\(ComfoAirSettingSelect, {key}, "
                    r"setting_selects_, SELECT_\w+\)",
                )
        # The lists of options that C++ has too.
        fans = re.search(r"FAN_CHOICES\[\] = \{([^}]+)\}", header)[1]
        self.assertEqual(len(fans.split(",")), len(options["balance_select"]))
        recorder = (ROOT / "components/comfoair/recorder.h").read_text()
        self.assertEqual(
            len(re.findall(r"^  FRAME_LOG_\w+ = \d", recorder, re.M)), len(options["frame_log"])
        )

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
        result, generated = self.run_config(second=("proxy_uart", {}), generate=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("set_proxy_uart_component(uart_second)", generated)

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
                result, _ = self.run_config(second=("proxy_uart", proxy))
                output = result.stdout + result.stderr
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(message, output)
                if "use" not in proxy:
                    self.assertIn("comfoair proxy_uart", output)

    def test_recorder(self):
        """The recorder is built only when one of its options is set."""
        result, generated = self.run_config(generate=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertNotIn("USE_COMFOAIR_RECORDER", generated)
        for key in (
            "frame_log",
            "frame_catalogue",
            "changed_frame",
            "panel_display",
            "read_all_data",
            "rf_telegram",
            "combiflow_exhaust_level",
            "combiflow_filter_full",
            "tap_uart",
        ):
            with self.subTest(option=key):
                options = {"entities": {key: {"name": key}}}
                if key == "tap_uart":
                    options = {"second": (key, {"tx_pin": None})}  # Only listens.
                result, generated = self.run_config(**options, generate=True)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertIn("#define USE_COMFOAIR_RECORDER", generated)
                setter = f"set_{key}("
                if key == "tap_uart":
                    setter = "set_tap_uart_component(uart_second)"
                self.assertIn(setter, generated)

    def test_invalid_tap_uart(self):
        """The tap needs 9600 8N1 with RX, on its own UART, and no proxy."""
        cases = [
            ({"baud_rate": 115200}, "requires baud rate 9600"),
            ({"parity": "EVEN"}, "requires parity NONE"),
            ({"rx_pin": None}, "declare a rx_pin"),
            ({"use": "uart_bus"}, "tap_uart must use a different UART than uart_id"),
        ]
        for tap, message in cases:
            with self.subTest(tap=tap):
                result, _ = self.run_config(second=("tap_uart", tap))
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(message, result.stdout + result.stderr)
        result, _ = self.run_config(second=("proxy_uart", {}), entities={"tap_uart": "uart_second"})
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("tap_uart is not needed with proxy_uart", result.stdout + result.stderr)


class SettingTests(unittest.TestCase):
    """The mode of the serial port, and the password for the reset of all settings."""

    def test_rs232_modes(self):
        """rs232_mode_select offers the chosen modes, always with the way back."""
        both = ["Panel", "PC master"]
        for options, labels, values in (
            ({}, ["Panel", "PC only", "PC master", "PC log mode"], "0, 1, 3, 4"),
            ({"modes": ["panel", "pc_master"]}, both, "0, 3"),
            ({"modes": ["PC_MASTER", "panel", "panel"]}, both, "0, 3"),
            (
                {"modes": ["panel", "pc_log"], "options": {"panel": "Bedienteil"}},
                ["Bedienteil", "PC log mode"],
                "0, 4",
            ),
            (  # The name of a mode that is not offered is free.
                {"modes": ["panel", "pc_master"], "options": {"pc_master": "PC only"}},
                ["Panel", "PC only"],
                "0, 3",
            ),
        ):
            with self.subTest(options=options):
                result, generated = ConfigTests().run_config(
                    entities={"rs232_mode_select": {"name": "S", **options}}, generate=True
                )
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertEqual(select_names(generated), labels)
                self.assertRegex(generated, rf"set_rs232_modes\(\{{{values}\}}\)")
        result, _ = ConfigTests().run_config(
            entities={"rs232_mode_select": {"name": "S", "options": {"pc_master": "PC only"}}}
        )
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("must differ", result.stdout + result.stderr)
        for modes, message in (
            (["pc_master"], "panel and at least one other"),
            (["panel"], "panel and at least one other"),
            ([], "panel and at least one other"),
            (["panel", "locked"], "locked"),
        ):
            with self.subTest(modes=modes):
                result, _ = ConfigTests().run_config(
                    entities={"rs232_mode_select": {"name": "S", "modes": modes}}
                )
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(message, result.stdout + result.stderr)
        # Only this select has modes.
        result, _ = ConfigTests().run_config(
            entities={"type_select": {"name": "S", "modes": ["left", "right"]}}
        )
        self.assertNotEqual(result.returncode, 0)

    def test_auto_load(self):
        """A function would load the kinds too late for components that depend on them."""
        self.assertIsInstance(comfoair.AUTO_LOAD, list)
        self.assertEqual(set(helper_comfoair) - set(comfoair.AUTO_LOAD), set())

    def test_settings_reset_password(self):
        """The password comes with its field, needs the button, and is optional."""
        reset = {"settings_reset": {"name": "Reset"}}
        field = {"name": "Password", "password": "Not a real one"}
        result, generated = ConfigTests().run_config(entities=reset, generate=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertNotIn("USE_TEXT\n", generated)  # Costs nothing without the password.
        self.assertNotIn("set_settings_reset_password", generated)
        result, generated = ConfigTests().run_config(
            entities={**reset, "settings_reset_password": field}, generate=True
        )
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("#define USE_TEXT\n", generated)
        self.assertIn('set_password("Not a real one")', generated)
        self.assertIn("set_settings_reset_password(", generated)
        # Hidden in the output that people paste into an issue.
        result, _ = ConfigTests().run_config(entities={**reset, "settings_reset_password": field})
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertNotRegex(result.stdout + result.stderr, r"password: ['\"]?Not a real one|legacy")
        for entities, message in (
            ({"settings_reset_password": field}, "needs settings_reset"),
            ({**reset, "settings_reset_password": {"name": "P"}}, "password"),
            ({**reset, "settings_reset_password": {**field, "password": ""}}, "password"),
            ({**reset, "settings_reset_password": {**field, "password": 1234}}, "quotes"),
            ({**reset, "settings_reset_password": {**field, "password": "x" * 256}}, "255"),
        ):
            with self.subTest(entities=entities):
                result, _ = ConfigTests().run_config(entities=entities)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(message, result.stdout + result.stderr)


class PanelTests(unittest.TestCase):
    """Buttons for the keys of a panel, and what only the panel sends."""

    def test_key_buttons(self):
        """The buttons for keys press the right ones for the time in the YAML."""
        self.assertEqual(comfoair.KEYS, ("fan", "mode", "clock", "temperature", "plus", "minus"))
        masks = dict(zip(comfoair.KEY_BUTTONS, (1, 2, 4, 8, 16, 32, 5), strict=True))
        entities = {key: {"name": key} for key in masks}
        result, generated = ConfigTests().run_config(entities=entities, generate=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        holds = {key: 188 if key == "weekly_program_keys" else 6 for key in masks}
        self.assertEqual(
            re.findall(r"add_key_button\(\w+, (\d+), (\d+)\)", generated),
            [(str(masks[key]), str(holds[key])) for key in masks],
        )
        for time, hold in (("16ms", "1"), ("1s", "62"), ("4080ms", "255")):
            with self.subTest(time=time):
                entities = {"mode_key": {"name": "K", "hold_time": time}}
                result, generated = ConfigTests().run_config(entities=entities, generate=True)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertRegex(generated, rf"add_key_button\(\w+, 2, {hold}\)")
        for time in ("0ms", "15ms", "4081ms", "5s"):
            with self.subTest(time=time):
                entities = {"clock_key": {"name": "K", "hold_time": time}}
                result, _ = ConfigTests().run_config(entities=entities)
                self.assertNotEqual(result.returncode, 0)

    def test_panel_options(self):
        """What only the panel sends needs a UART that hears the panel."""
        for key in comfoair.PANEL_OPTIONS:
            with self.subTest(option=key):
                entities = {key: {"name": key}}
                result, _ = ConfigTests().run_config(entities=entities)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("needs proxy_uart or tap_uart", result.stdout + result.stderr)
        for second in (("proxy_uart", {}), ("tap_uart", {"tx_pin": None})):
            entities = {"panel_key": {"name": "K"}}
            result, _ = ConfigTests().run_config(entities=entities, second=second)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)


class DocumentationTests(unittest.TestCase):
    """The list of all options is complete."""

    def test_entity_list(self):
        """doc/entities.md names every option once, and no other."""
        page = (ROOT / "doc/entities.md").read_text()
        others = page.index("## Options without a value of their own")
        tables = page[:others] + page[page.index("\n## ", others) :]
        listed = []
        for row in re.findall(r"^\| (`.*?) \|", tables, re.MULTILINE):
            for key in re.findall(r"`(\w+)`", row):
                numbers = range(1, 5) if "_N" in key else (1,)
                listed += [key.replace("_N", f"_{number}") for number in numbers]
        options = [key for keys in ALL_ENTITIES.values() for key in keys]
        self.assertEqual(sorted(listed), sorted(options))
        self.assertIn(f"There are {len(options)} options", page)
        self.assertIn(
            f"{len(options)} options, see [the list]", (ROOT / "REFERENCE.md").read_text()
        )


class AccessoryTests(unittest.TestCase):
    """The accessories are chosen by their options."""

    def test_accessories(self):
        """The accessories are built only with one of their options, and match the C++ enums."""
        run = ConfigTests().run_config
        result, generated = run(entities={"filter_hours": {"name": "F"}}, generate=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertNotIn("USE_COMFOAIR_ACCESSORIES", generated)
        self.assertNotIn("set_accessory", generated)
        for key in ("analog_input_1", "error_active", "cooling_faults", "ewt_speed_up"):
            with self.subTest(option=key):
                result, generated = run(entities={key: {"name": key}}, generate=True)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertIn("#define USE_COMFOAIR_ACCESSORIES", generated)
        header = (ROOT / "components/comfoair/accessories.h").read_text()
        for kind, keys in comfoair.ACCESSORIES.items():
            with self.subTest(kind=kind):
                name = str(comfoair.ACCESSORY_ENUMS[kind]).rsplit("::", 1)[-1]
                body = header.split(f"enum class {name} : uint8_t")[1].split("};")[0]
                values = re.findall(r"^\s*(\w+),", body, re.MULTILINE)
                self.assertEqual(values.pop(), "COUNT")
                self.assertEqual(sorted(values), sorted(key.upper() for key in keys))
        # The limits the component checks are those of the options.
        limits = {}
        for side in ("minimum", "maximum"):
            body = header.split(f"static uint8_t number_{side}_(uint8_t index)")[1]
            values = body.split("ewt[] = {")[1].split("}")[0]
            limits[side] = [int(value) for value in values.split(",")]
        ewt = [key for key in comfoair.ACCESSORIES["number"] if "_input_" not in key]
        result, _ = run(entities={key: {"name": key} for key in ewt})
        validated = yaml.safe_load(result.stdout)["comfoair"]
        self.assertEqual([validated[key]["min_value"] for key in ewt], limits["minimum"])
        self.assertEqual([validated[key]["max_value"] for key in ewt], limits["maximum"])



class IntegrationPolicyTests(unittest.TestCase):
    """Review-profile-specific checks, independent of the historical config suite."""

    def test_integration_write_guard(self):
        """Only explicit basic control on a direct bus is accepted."""
        for mode, value in ((None, "false"), ("level_and_temperature", "true")):
            options = {} if mode is None else {"integration_writes": mode}
            result, generated = ConfigTests().run_config(entities=options, generate=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn(f"set_integration_basic_writes({value})", generated)
        result, _ = ConfigTests().run_config(
            second=("proxy_uart", {}), entities={"integration_writes": "level_and_temperature"}
        )
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("may not originate control writes", result.stderr + result.stdout)
        for rejected in ("full", "installer", "all", True):
            with self.subTest(rejected=rejected):
                result, _ = ConfigTests().run_config(entities={"integration_writes": rejected})
                self.assertNotEqual(result.returncode, 0)


if __name__ == "__main__":
    unittest.main()
