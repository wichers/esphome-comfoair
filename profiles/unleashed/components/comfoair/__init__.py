"""Creates module ComfoAir

Part of ComfoAir Unleashed (GPL-3.0). Based on esphome-comfoair by wichers and
contributors, https://github.com/wichers/esphome-comfoair, and modified since
December 2026.
"""

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import (
    binary_sensor,
    button,
    climate,
    number,
    select,
    sensor,
    switch,
    text,
    text_sensor,
    uart,
)
from esphome.const import (
    CONF_DISABLED_BY_DEFAULT,
    CONF_FILTERS,
    CONF_ID,
    CONF_MAX_VALUE,
    CONF_MIN_VALUE,
    CONF_OPTIONS,
    CONF_PASSWORD,
    CONF_STEP,
    CONF_UART_ID,
    DEVICE_CLASS_COLD,
    DEVICE_CLASS_CONNECTIVITY,
    DEVICE_CLASS_DURATION,
    DEVICE_CLASS_EMPTY,
    DEVICE_CLASS_HEAT,
    DEVICE_CLASS_HUMIDITY,
    DEVICE_CLASS_OPENING,
    DEVICE_CLASS_PROBLEM,
    DEVICE_CLASS_RUNNING,
    DEVICE_CLASS_TEMPERATURE,
    DEVICE_CLASS_VOLTAGE,
    ENTITY_CATEGORY_CONFIG,
    ENTITY_CATEGORY_DIAGNOSTIC,
    ICON_AIR_FILTER,
    ICON_FAN,
    STATE_CLASS_MEASUREMENT,
    STATE_CLASS_TOTAL_INCREASING,
    UNIT_CELSIUS,
    UNIT_HOUR,
    UNIT_MINUTE,
    UNIT_PERCENT,
    UNIT_REVOLUTIONS_PER_MINUTE,
    UNIT_SECOND,
    UNIT_VOLT,
)

comfoair_ns = cg.esphome_ns.namespace("comfoair")

# ESPHome codegen handles intentionally mirror their generated C++ class names.
# pylint: disable=invalid-name
ComfoAirComponent = comfoair_ns.class_(
    "ComfoAirComponent", climate.Climate, cg.Component, uart.UARTDevice
)
ComfoAirSizeSelect = comfoair_ns.class_("ComfoAirSizeSelect", select.Select)
ComfoAirSettingNumber = comfoair_ns.class_("ComfoAirSettingNumber", number.Number)
ComfoAirOptionSwitch = comfoair_ns.class_("ComfoAirOptionSwitch", switch.Switch)
ComfoAirSettingSelect = comfoair_ns.class_("ComfoAirSettingSelect", select.Select)
ComfoAirActionButton = comfoair_ns.class_("ComfoAirActionButton", button.Button)
ComfoAirKeyButton = comfoair_ns.class_("ComfoAirKeyButton", button.Button)
ComfoAirPasswordText = comfoair_ns.class_("ComfoAirPasswordText", text.Text)
# pylint: enable=invalid-name

DEPENDENCIES = ["uart"]
AUTO_LOAD = [
    "sensor",
    "climate",
    "binary_sensor",
    "text_sensor",
    "select",
    "number",
    "button",
    "switch",
    "text",
]
CONF_PROXY_UART_ID = "proxy_uart"
CONF_TAP_UART_ID = "tap_uart"
CONF_COMMUNICATION_TIMEOUT = "communication_timeout"
CONF_CLIMATE_TEMPERATURE_SOURCE = "climate_temperature_source"
CONF_EFFICIENCY_MIN_TEMPERATURE_DIFFERENCE = "efficiency_min_temperature_difference"
CONF_CLIMATE_ABSENT_FAN_MODE = "climate_absent_fan_mode"
CONF_CLIMATE_OFF_MODE = "climate_off_mode"
CONF_CLIMATE_AUTO_FAN_MODE = "climate_auto_fan_mode"
CONF_CLIMATE_FAN_PRESETS = "climate_fan_presets"

UNIT_WEEK = "w"

ICON_ALERT = "mdi:alert-circle-outline"
ICON_COG = "mdi:cog"
ICON_FAN_SPEED = "mdi:fan-speed-2"
ICON_INFORMATION = "mdi:information-outline"
ICON_PRESENT = "mdi:checkbox-marked-circle-outline"
ICON_SUMMER = "mdi:weather-sunny"
ICON_VALVE = "mdi:valve"


# Writable installer options (0xD7).
CONF_TYPE_SELECT = "type_select"
CONF_ENTHALPY_SELECT = "enthalpy_select"
CONF_EWT_SELECT = "ewt_select"
CONF_FROST_PROTECTION_SELECT = "frost_protection_select"

# Key presses of a CC-Ease (0x37), checked on its display (0x3C).
CONF_BALANCE_SELECT = "balance_select"
CONF_HOLD_TIME = "hold_time"

# Who may use the serial line (0x9B, 0x9C).
CONF_RS232_MODE_SELECT = "rs232_mode_select"
CONF_MODES = "modes"

# Command 0xDB.
CONF_SETTINGS_RESET = "settings_reset"
CONF_SETTINGS_RESET_PASSWORD = "settings_reset_password"

# Recorder (recorder.h).
CONF_FRAME_LOG = "frame_log"
CONF_FRAME_CATALOGUE = "frame_catalogue"
CONF_CHANGED_FRAME = "changed_frame"
CONF_PANEL_DISPLAY = "panel_display"
CONF_READ_ALL_DATA = "read_all_data"
# Only overheard: from a wall panel or a radio sender, or from the unit to a Combiflow.
CONF_PANEL_ROOM_TEMPERATURE = "panel_room_temperature"
CONF_PANEL_VERSION = "panel_version"
CONF_PANEL_CLOCK = "panel_clock"
CONF_PANEL_KEY = "panel_key"
CONF_RF_TELEGRAM = "rf_telegram"
CONF_COMBIFLOW_EXHAUST_LEVEL = "combiflow_exhaust_level"
CONF_COMBIFLOW_FILTER_FULL = "combiflow_filter_full"
# Only what the panel itself sends: the ESP hears that with one of the two UARTs.
PANEL_OPTIONS = (
    CONF_PANEL_ROOM_TEMPERATURE,
    CONF_PANEL_VERSION,
    CONF_PANEL_CLOCK,
    CONF_PANEL_KEY,
)
# The recorder takes memory, so it is built only when one of these is set.
RECORDER_OPTIONS = (
    CONF_FRAME_LOG,
    CONF_FRAME_CATALOGUE,
    CONF_CHANGED_FRAME,
    CONF_PANEL_DISPLAY,
    CONF_READ_ALL_DATA,
    CONF_TAP_UART_ID,
    *PANEL_OPTIONS,
    CONF_RF_TELEGRAM,
    CONF_COMBIFLOW_EXHAUST_LEVEL,
    CONF_COMBIFLOW_FILTER_FULL,
)

# Inputs that can ask for more air: 0 to 10 V, and a radio sensor.
ANALOG_INPUTS = tuple(f"analog_input_{number}" for number in range(1, 5))
SIGNAL_INPUTS = (*ANALOG_INPUTS, "rf_input")

# Options of the selects, in the order of the values in C++.
SELECT_OPTIONS = {
    "size_select": ["Large", "Small"],
    "type_select": ["Left", "Right"],
    "enthalpy_select": ["Absent", "Present", "Present without sensor"],
    "ewt_select": ["Absent", "Regulated", "Unregulated", "Unregulated (ComfoAir 180)"],
    "frame_log": ["Disabled", "Changes", "All frames"],
    "balance_select": ["Supply and exhaust", "Supply only", "Exhaust only"],
    "frost_protection_select": ["Guaranteed", "High", "Nominal", "Economy"],
    "priority_select": ["Analog inputs", "Weekly program"],
    "rs232_mode_select": ["Panel", "PC only", "PC master", "PC log mode"],
    **{f"{name}_mode": ["Control", "Regulate"] for name in SIGNAL_INPUTS},
    **{f"{name}_direction": ["Positive", "Negative"] for name in SIGNAL_INPUTS},
}

# The modes of rs232_mode_select, with their values in command 0x9B.
RS232_MODES = {"panel": 0, "pc_only": 1, "pc_master": 3, "pc_log": 4}

# Keys in the YAML for the options that can have names of their own, in the same order.
OPTION_KEYS = {
    CONF_BALANCE_SELECT: ("both", "supply_only", "exhaust_only"),
    CONF_FROST_PROTECTION_SELECT: ("guaranteed", "high", "nominal", "economy"),
    CONF_TYPE_SELECT: ("left", "right"),
    CONF_ENTHALPY_SELECT: ("absent", "present", "present_without_sensor"),
    CONF_EWT_SELECT: ("absent", "regulated", "unregulated", "unregulated_ca180"),
    CONF_RS232_MODE_SELECT: tuple(RS232_MODES),
    "priority_select": ("analog_inputs", "weekly_program"),
    **{f"{name}_mode": ("control", "regulate") for name in SIGNAL_INPUTS},
    **{f"{name}_direction": ("positive", "negative") for name in SIGNAL_INPUTS},
}

# Buttons that press keys of a CC-Ease: the keys, in the order of ComfoAirKey, and how
# long they are held.
KEYS = ("fan", "mode", "clock", "temperature", "plus", "minus")
KEY_BUTTONS = {
    **{f"{key}_key": ((key,), "100ms") for key in KEYS},
    # The only way to the program in the unit. All other menus have options of their own.
    "weekly_program_keys": (("fan", "clock"), "3s"),
}


# Settings stay disabled in Home Assistant until somebody enables them.
HIDDEN = {cv.Optional(CONF_DISABLED_BY_DEFAULT, default=True): cv.boolean}


def _measurement_schema(*, device_class=DEVICE_CLASS_EMPTY, accuracy_decimals=0, **kwargs):
    """A sensor with the usual settings of a measurement."""
    return sensor.sensor_schema(
        device_class=device_class,
        accuracy_decimals=accuracy_decimals,
        state_class=STATE_CLASS_MEASUREMENT,
        **kwargs,
    )


def _temperature_schema():
    return _measurement_schema(
        device_class=DEVICE_CLASS_TEMPERATURE, unit_of_measurement=UNIT_CELSIUS, accuracy_decimals=1
    )


def _percent_schema(icon=ICON_FAN, **kwargs):
    return _measurement_schema(unit_of_measurement=UNIT_PERCENT, icon=icon, **kwargs)


# The unit reports temperatures in 0.5 °C steps. Readings arrive every few
# seconds when a panel shares the line (the ESP decodes the panel's replies too),
# so a time-based mean is used: the average of all readings of one minute,
# sent once a minute. It gives 0.1 °C steps and stops 22.0/22.5 flicker.
# A filters: entry in the YAML replaces this default; filters: [] turns it off.
DEFAULT_TEMPERATURE_FILTERS = [{"throttle_average": "60s"}]


def _smoothed_temperature_schema():
    """T1-T4: temperature schema with a one-minute mean unless filters are given."""

    def default_filters(value):
        if isinstance(value, dict) and CONF_FILTERS not in value:
            value = {**value, CONF_FILTERS: DEFAULT_TEMPERATURE_FILTERS}
        return value

    return cv.All(
        default_filters,
        _temperature_schema(),
    )


def _hours_counter_schema(**kwargs):
    """Operating-hour counters only increase, so HA keeps totals for them."""
    return sensor.sensor_schema(
        device_class=DEVICE_CLASS_DURATION,
        unit_of_measurement=UNIT_HOUR,
        accuracy_decimals=0,
        state_class=STATE_CLASS_TOTAL_INCREASING,
        entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        **kwargs,
    )


def _minutes_schema():
    """Delay settings and durations reported in minutes."""
    return _measurement_schema(
        device_class=DEVICE_CLASS_DURATION,
        unit_of_measurement=UNIT_MINUTE,
        entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
    )


def _diagnostic_flag_schema(icon=ICON_PRESENT):
    """Flags about installed parts and options from the status reply."""
    return binary_sensor.binary_sensor_schema(icon=icon, entity_category=ENTITY_CATEGORY_DIAGNOSTIC)


def _running_schema(icon):
    return binary_sensor.binary_sensor_schema(device_class=DEVICE_CLASS_RUNNING, icon=icon)


def _problem_schema(icon):
    return binary_sensor.binary_sensor_schema(device_class=DEVICE_CLASS_PROBLEM, icon=icon)


def _validate_limits(config):
    """The lower limit must be below the upper one."""
    if config[CONF_MIN_VALUE] >= config[CONF_MAX_VALUE]:
        raise cv.Invalid("min_value must be less than max_value")
    return config


# Device limits per fan level (P30..P37 in the installer manual). Absent also
# accepts 0, which stops that fan; 1..14 is not allowed.
FAN_LEVEL_LIMITS = {
    "absent": (0, 97),
    "low": (16, 98),
    "medium": (17, 99),
    "high": (18, 100),
}


def _setting_number_schema(low, high, *, unit, icon, step=1, **kwargs):
    """A writable unit setting; the unit's reply sets its value, YAML only the UI limits."""
    if isinstance(step, int):
        limit = cv.int_range(min=low, max=high)
        step_validator = cv.int_range(min=1, max=high - low)
    else:
        # Half-degree settings accept multiples of the device step only.
        limit = cv.float_range(min=low, max=high)
        step_validator = cv.one_of(0.5, 1, 1.5, 2, float=True)
    return cv.All(
        number.number_schema(
            ComfoAirSettingNumber,
            unit_of_measurement=unit,
            icon=icon,
            entity_category=ENTITY_CATEGORY_CONFIG,
            **kwargs,
        ).extend(
            {
                cv.Optional(CONF_MIN_VALUE, default=low): limit,
                cv.Optional(CONF_MAX_VALUE, default=high): limit,
                cv.Optional(CONF_STEP, default=step): step_validator,
                **HIDDEN,
            }
        ),
        _validate_limits,
    )


def _minutes_number_schema(low, high):
    return _setting_number_schema(low, high, unit=UNIT_MINUTE, icon="mdi:timer-cog-outline")


def _temperature_number_schema(low, high, **kwargs):
    return _setting_number_schema(
        low,
        high,
        unit=UNIT_CELSIUS,
        icon="mdi:thermometer",
        device_class=DEVICE_CLASS_TEMPERATURE,
        **kwargs,
    )


def _percent_number_schema(low, high, icon="mdi:percent-outline"):
    return _setting_number_schema(low, high, unit=UNIT_PERCENT, icon=icon)


def _option_switch_schema():
    """Installer options; a wrong value can disable parts of the unit."""
    return switch.switch_schema(
        ComfoAirOptionSwitch,
        icon=ICON_COG,
        entity_category=ENTITY_CATEGORY_CONFIG,
        default_restore_mode="DISABLED",
    ).extend(HIDDEN)


def _names_differ(config):
    if len(set(config.values())) != len(config):
        raise cv.Invalid("The names must differ")
    return config


def _names_schema(key, validator):
    """A name for each option of a select, by default the English one."""
    names = zip(OPTION_KEYS[key], SELECT_OPTIONS[key], strict=True)
    schema = cv.Schema({cv.Optional(option, default=name): validator for option, name in names})
    # This select need not offer all of them, see _rs232_mode_schema().
    return schema if key == CONF_RS232_MODE_SELECT else cv.All(schema, _names_differ)


def _option_names(key):
    """The names of a select's options, to be set in the YAML."""
    name = cv.All(cv.string_strict, cv.Length(min=1))
    return {cv.Optional(CONF_OPTIONS, default={}): _names_schema(key, name)}


def _setting_select_schema(key):
    return select.select_schema(
        ComfoAirSettingSelect,
        icon=ICON_COG,
        entity_category=ENTITY_CATEGORY_CONFIG,
    ).extend(
        {
            **HIDDEN,
            **_option_names(key),
        }
    )


def _rs232_modes(value):
    """The modes to offer, in the order of the table. "panel" ends the others."""
    modes = cv.ensure_list(cv.one_of(*RS232_MODES, lower=True))(value)
    if "panel" not in modes or len(set(modes)) < 2:
        raise cv.Invalid("Offer panel and at least one other mode")
    return [mode for mode in RS232_MODES if mode in modes]


def _rs232_mode_schema():
    """A select that offers the chosen modes."""

    def offered_names_differ(config):
        _names_differ({mode: config[CONF_OPTIONS][mode] for mode in config[CONF_MODES]})
        return config

    schema = _setting_select_schema(CONF_RS232_MODE_SELECT)
    modes = {cv.Optional(CONF_MODES, default=list(RS232_MODES)): _rs232_modes}
    return cv.All(schema.extend(modes), offered_names_differ)


def _button_schema(icon, category=ENTITY_CATEGORY_CONFIG, button_class=ComfoAirActionButton):
    return button.button_schema(button_class, icon=icon, entity_category=category)


def _key_button_schema(hold_time):
    """The unit counts how long a key is held in steps of 16 ms, up to 255 of them."""
    return _button_schema("mdi:gesture-tap-button", button_class=ComfoAirKeyButton).extend(
        {
            cv.Optional(CONF_HOLD_TIME, default=hold_time): cv.All(
                cv.positive_time_period_milliseconds,
                cv.Range(
                    min=cv.TimePeriod(milliseconds=16),
                    max=cv.TimePeriod(milliseconds=255 * 16),
                ),
            ),
            **HIDDEN,
        }
    )


def _diagnostic_text_schema(icon=ICON_INFORMATION):
    return text_sensor.text_sensor_schema(icon=icon, entity_category=ENTITY_CATEGORY_DIAGNOSTIC)


def _input_schema():
    return binary_sensor.binary_sensor_schema(icon="mdi:electric-switch")


# The entities by kind, in the order in which they are created.
helper_comfoair = {
    "sensor": {
        "response_age": _measurement_schema(
            device_class=DEVICE_CLASS_DURATION,
            unit_of_measurement=UNIT_SECOND,
            accuracy_decimals=1,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        # Fan speeds in % and RPM. Home Assistant's speed class is for m/s or km/h.
        "intake_fan_speed": _percent_schema(),
        "exhaust_fan_speed": _percent_schema(),
        "intake_fan_speed_rpm": _measurement_schema(
            unit_of_measurement=UNIT_REVOLUTIONS_PER_MINUTE,
            icon=ICON_FAN,
        ),
        "exhaust_fan_speed_rpm": _measurement_schema(
            unit_of_measurement=UNIT_REVOLUTIONS_PER_MINUTE,
            icon=ICON_FAN,
        ),
        "ventilation_level": _measurement_schema(icon=ICON_FAN_SPEED),
        "outside_air_temperature": _smoothed_temperature_schema(),
        "supply_air_temperature": _smoothed_temperature_schema(),
        "return_air_temperature": _smoothed_temperature_schema(),
        "exhaust_air_temperature": _smoothed_temperature_schema(),
        "enthalpy_temperature": _temperature_schema(),
        "ewt_temperature": _temperature_schema(),
        "reheating_temperature": _temperature_schema(),
        "kitchen_hood_temperature": _temperature_schema(),
        # Current fan levels (0xCE bytes 6-7) are percentages, not air volumes.
        "return_air_level": _percent_schema(),
        "supply_air_level": _percent_schema(),
        "bypass_valve": _percent_schema(ICON_VALVE),
        # Bypass control values (0xE0) are unitless controller numbers.
        "bypass_factor": _measurement_schema(
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        "bypass_step": _measurement_schema(
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        "bypass_correction": _measurement_schema(
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        "bypass_open_hours": _hours_counter_schema(),
        "motor_current_bypass": _measurement_schema(
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        "motor_current_preheating": _measurement_schema(
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        "preheating_hours": _hours_counter_schema(),
        **{f"level{level}_hours": _hours_counter_schema() for level in range(4)},
        "frost_protection_hours": _hours_counter_schema(),
        "frost_protection_minutes": _minutes_schema(),
        "filter_hours": _hours_counter_schema(icon=ICON_AIR_FILTER),
        "bathroom_switch_on_delay_minutes": _minutes_schema(),
        "bathroom_switch_off_delay_minutes": _minutes_schema(),
        "l1_switch_off_delay_minutes": _minutes_schema(),
        "boost_ventilation_minutes": _minutes_schema(),
        "filter_warning_weeks": _measurement_schema(
            unit_of_measurement=UNIT_WEEK,
            icon=ICON_AIR_FILTER,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        "rf_high_time_short_minutes": _minutes_schema(),
        "rf_high_time_long_minutes": _minutes_schema(),
        "extractor_hood_switch_off_delay_minutes": _minutes_schema(),
        "heat_recovery_efficiency": _percent_schema("mdi:heat-wave", accuracy_decimals=1),
        "supply_air_efficiency": _percent_schema("mdi:heat-wave", accuracy_decimals=1),
        "filter_weeks_remaining": _measurement_schema(
            unit_of_measurement=UNIT_WEEK, icon=ICON_AIR_FILTER
        ),
        "running_level": _measurement_schema(icon=ICON_FAN),
        CONF_PANEL_ROOM_TEMPERATURE: _temperature_schema(),
        CONF_COMBIFLOW_EXHAUST_LEVEL: _percent_schema(),
    },
    "binary_sensor": {
        "connected": binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_CONNECTIVITY,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        "bypass_present": _diagnostic_flag_schema(),
        "enthalpy_present": _diagnostic_flag_schema(),
        "ewt_present": _diagnostic_flag_schema(),
        "options_present": _diagnostic_flag_schema(),
        "fireplace_present": _diagnostic_flag_schema(),
        "kitchen_hood_present": _diagnostic_flag_schema(),
        "postheating_present": _diagnostic_flag_schema(),
        "postheating_pwm_mode_present": _diagnostic_flag_schema(),
        "preheating_present": _diagnostic_flag_schema(),
        "bypass_valve_open": binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_OPENING,
            icon=ICON_VALVE,
        ),
        "preheating_state": binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_HEAT,
        ),
        "preheating_active": binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_HEAT,
        ),
        "summer_mode": binary_sensor.binary_sensor_schema(
            icon=ICON_SUMMER,
        ),
        "supply_fan_active": _running_schema(ICON_FAN),
        "frost_protection_active": binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_COLD,
        ),
        "filter_status_full": _problem_schema(ICON_AIR_FILTER),
        **{
            f"p{number}_active": _diagnostic_flag_schema(ICON_COG)
            for number in (*range(10, 20), *range(90, 98))
        },
        "l1_switch_input": _input_schema(),
        "l2_switch_input": _input_schema(),
        "bathroom_switch_input": _input_schema(),
        "kitchen_hood_switch_input": _input_schema(),
        "external_filter_input": _input_schema(),
        "heat_recovery_input": _input_schema(),
        "bathroom_switch_2_input": _input_schema(),
        "boost_ventilation_active": _running_schema("mdi:fan-clock"),
        "init_mode_active": _running_schema(ICON_COG),
        "auto_mode_active": binary_sensor.binary_sensor_schema(icon="mdi:calendar-clock"),
        "sensor_demand_active": _running_schema("mdi:sine-wave"),
        "time_delay_active": _running_schema("mdi:timer-sand"),
        "internal_filter_full": _problem_schema(ICON_AIR_FILTER),
        "external_filter_full": _problem_schema(ICON_AIR_FILTER),
        "frost_symbol_active": binary_sensor.binary_sensor_schema(icon="mdi:snowflake"),
        CONF_COMBIFLOW_FILTER_FULL: _problem_schema(ICON_AIR_FILTER),
    },
    "text_sensor": {
        "type": _diagnostic_text_schema(),
        "size": _diagnostic_text_schema(),
        "filter_status": text_sensor.text_sensor_schema(icon=ICON_AIR_FILTER),
        "error_status": text_sensor.text_sensor_schema(icon=ICON_ALERT),
        "frost_protection_level": text_sensor.text_sensor_schema(
            icon=ICON_INFORMATION,
        ),
        "preheating_valve": text_sensor.text_sensor_schema(icon=ICON_VALVE),
        "bootloader_version": _diagnostic_text_schema(),
        "firmware_version": _diagnostic_text_schema(),
        "connector_board_version": _diagnostic_text_schema(),
        "component_version": _diagnostic_text_schema(),
        "cc_ease_version": _diagnostic_text_schema(),
        "last_error": _diagnostic_text_schema(ICON_ALERT),
        "second_last_error": _diagnostic_text_schema(ICON_ALERT),
        "third_last_error": _diagnostic_text_schema(ICON_ALERT),
        CONF_CHANGED_FRAME: _diagnostic_text_schema("mdi:swap-horizontal"),
        CONF_PANEL_DISPLAY: _diagnostic_text_schema("mdi:dock-window"),
        CONF_PANEL_VERSION: _diagnostic_text_schema(),
        CONF_PANEL_CLOCK: _diagnostic_text_schema("mdi:clock-outline"),
        CONF_PANEL_KEY: _diagnostic_text_schema("mdi:gesture-tap-button"),
        CONF_RF_TELEGRAM: _diagnostic_text_schema("mdi:remote"),
    },
    "select": {
        "size_select": select.select_schema(
            ComfoAirSizeSelect,
            entity_category=ENTITY_CATEGORY_CONFIG,
        ).extend(HIDDEN),
        CONF_TYPE_SELECT: _setting_select_schema(CONF_TYPE_SELECT),
        CONF_ENTHALPY_SELECT: _setting_select_schema(CONF_ENTHALPY_SELECT),
        CONF_EWT_SELECT: _setting_select_schema(CONF_EWT_SELECT),
        CONF_FRAME_LOG: select.select_schema(
            ComfoAirSettingSelect, icon=ICON_COG, entity_category=ENTITY_CATEGORY_CONFIG
        ),
        CONF_BALANCE_SELECT: select.select_schema(
            ComfoAirSettingSelect, icon="mdi:swap-vertical"
        ).extend(_option_names(CONF_BALANCE_SELECT)),
        CONF_FROST_PROTECTION_SELECT: _setting_select_schema(CONF_FROST_PROTECTION_SELECT),
        CONF_RS232_MODE_SELECT: _rs232_mode_schema(),
    },
    "switch": {
        "preheating_installed": _option_switch_schema(),
        "bypass_installed": _option_switch_schema(),
        "fireplace_installed": _option_switch_schema(),
        "kitchen_hood_installed": _option_switch_schema(),
        "postheating_installed": _option_switch_schema(),
        "postheating_pwm_mode": _option_switch_schema(),
        "postheating_speed_up": _option_switch_schema(),
        # Daily controls, not settings: shown with the climate entity. The boost
        # is never restored by the ESP.
        "boost_ventilation": switch.switch_schema(
            ComfoAirOptionSwitch, icon="mdi:fan-plus", default_restore_mode="DISABLED"
        ),
        "init_mode": _option_switch_schema(),
    },
    "number": {
        **{
            f"{side}_air_level_{level}": _percent_number_schema(low, high, ICON_FAN)
            for side in ("return", "supply")
            for level, (low, high) in FAN_LEVEL_LIMITS.items()
        },
        "bathroom_switch_on_delay": _minutes_number_schema(0, 15),
        "bathroom_switch_off_delay": _minutes_number_schema(0, 120),
        "l1_switch_off_delay": _minutes_number_schema(0, 120),
        "boost_ventilation_time": _minutes_number_schema(0, 120),
        "filter_warning_interval": _setting_number_schema(
            10, 26, unit=UNIT_WEEK, icon=ICON_AIR_FILTER
        ),
        "rf_high_time_short": _minutes_number_schema(1, 20),
        "rf_high_time_long": _minutes_number_schema(1, 120),
        "extractor_hood_switch_off_delay": _minutes_number_schema(0, 180),
        "comfort_temperature_number": _temperature_number_schema(12, 28, step=0.5),
    },
    "button": {
        "sync_fan_levels": _button_schema("mdi:sync"),
        "filter_reset": _button_schema(ICON_AIR_FILTER),
        "error_reset": _button_schema("mdi:alert-circle-check"),
        "self_test": _button_schema("mdi:clipboard-check-outline").extend(HIDDEN),
        CONF_SETTINGS_RESET: _button_schema("mdi:restore-alert").extend(HIDDEN),
        CONF_READ_ALL_DATA: _button_schema("mdi:download-outline", ENTITY_CATEGORY_DIAGNOSTIC),
        CONF_FRAME_CATALOGUE: _button_schema(
            "mdi:format-list-bulleted", ENTITY_CATEGORY_DIAGNOSTIC
        ),
    },
    "text": {
        CONF_SETTINGS_RESET_PASSWORD: text.text_schema(
            ComfoAirPasswordText,
            icon="mdi:form-textbox-password",
            entity_category=ENTITY_CATEGORY_CONFIG,
            mode="PASSWORD",
        ).extend(
            {
                cv.Required(CONF_PASSWORD): cv.sensitive(
                    cv.All(cv.string_strict, cv.Length(min=1, max=255))
                ),
                **HIDDEN,
            }
        ),
    },
}


# Accessories a unit can have. They take memory, so they are built only when one
# of them is configured. The name in capitals is the name in accessories.h.
ACCESSORIES = {
    "sensor": {
        **{
            f"{name}_voltage": _measurement_schema(
                device_class=DEVICE_CLASS_VOLTAGE,
                unit_of_measurement=UNIT_VOLT,
                accuracy_decimals=2,
            )
            for name in ANALOG_INPUTS
        },
        **{name: _percent_schema("mdi:sine-wave") for name in ANALOG_INPUTS},
        **{
            f"{name}_{side}_demand": _percent_schema()
            for name in ANALOG_INPUTS
            for side in ("supply", "exhaust")
        },
        "enthalpy_humidity": _measurement_schema(
            device_class=DEVICE_CLASS_HUMIDITY, unit_of_measurement=UNIT_PERCENT
        ),
        "enthalpy_coefficient": _percent_schema(
            "mdi:percent-outline", entity_category=ENTITY_CATEGORY_DIAGNOSTIC
        ),
        "enthalpy_timer": _minutes_schema(),
        "postheating_power": _measurement_schema(icon="mdi:radiator"),
        "postheating_power_i": _measurement_schema(
            icon="mdi:radiator", entity_category=ENTITY_CATEGORY_DIAGNOSTIC
        ),
        "cooling_status": _measurement_schema(icon="mdi:snowflake"),
        "cooling_evaporator_temperature": _temperature_schema(),
        "cooling_condenser_temperature": _temperature_schema(),
        "cooling_outlet_temperature": _temperature_schema(),
        "cooling_fan_speed_up": _percent_schema(),
    },
    "binary_sensor": {
        "rf_module_present": _diagnostic_flag_schema(),
        "rf_learning_mode": binary_sensor.binary_sensor_schema(
            icon="mdi:remote", entity_category=ENTITY_CATEGORY_DIAGNOSTIC
        ),
        **{
            f"{name}_sensor_present": _diagnostic_flag_schema()
            for name in (
                "outside_air",
                "supply_air",
                "return_air",
                "exhaust_air",
                "ewt",
                "reheating",
                "kitchen_hood",
            )
        },
        "postheating_speed_up_present": _diagnostic_flag_schema(),
        "error_active": _problem_schema(ICON_ALERT),
    },
    "text_sensor": {
        "preheating_history": _diagnostic_text_schema("mdi:history"),
        "cooling_faults": _diagnostic_text_schema(ICON_ALERT),
        "cooling_version": _diagnostic_text_schema(),
        "cc_luxe_version": _diagnostic_text_schema(),
        "key_status": _diagnostic_text_schema("mdi:gesture-tap-button"),
        "rf_address": _diagnostic_text_schema("mdi:remote"),
        "rf_device_id": _diagnostic_text_schema("mdi:remote"),
    },
    "number": {
        **{
            f"{name}_{setting}": _percent_number_schema(0, high)
            for name in SIGNAL_INPUTS
            for setting, high in (("minimum", 99), ("maximum", 100), ("setpoint", 100))
        },
        "ewt_low_temperature": _temperature_number_schema(0, 15),
        "ewt_high_temperature": _temperature_number_schema(10, 25),
        "ewt_speed_up": _percent_number_schema(0, 99, ICON_FAN),
        "kitchen_hood_speed_up": _percent_number_schema(0, 99, ICON_FAN),
        "postheating_target_temperature": _temperature_number_schema(5, 40),
    },
    "switch": {f"{name}_enabled": _option_switch_schema() for name in SIGNAL_INPUTS},
    "select": {
        **{f"{name}_mode": _setting_select_schema(f"{name}_mode") for name in SIGNAL_INPUTS},
        **{
            f"{name}_direction": _setting_select_schema(f"{name}_direction")
            for name in SIGNAL_INPUTS
        },
        "priority_select": _setting_select_schema("priority_select"),
    },
}
ACCESSORY_ENUMS = {
    kind: comfoair_ns.enum("Accessory" + kind.title().replace("_", ""), is_class=True)
    for kind in ACCESSORIES
}
entity_schemas = cv.Schema(
    {
        **{
            cv.Optional(key): schema
            for keys in (*helper_comfoair.values(), *ACCESSORIES.values())
            for key, schema in keys.items()
        },
        **{
            cv.Optional(key): _key_button_schema(hold_time)
            for key, (_, hold_time) in KEY_BUTTONS.items()
        },
    }
)


def _own_name(standard, kind):
    """ESPHome and Home Assistant give the names of the standard modes their own meaning."""

    def validator(value):
        value = cv.All(cv.string_strict, cv.Length(min=1))(value)
        if value.upper() in standard:
            raise cv.Invalid(f"{value} is the name of a standard {kind}")
        return value

    return validator


CONFIG_SCHEMA = (
    climate.climate_schema(ComfoAirComponent, icon="mdi:hvac")
    .extend(
        {
            cv.Optional("integration_raw_diagnostics", default=False): cv.boolean,
            cv.Optional("integration_writes", default="none"): cv.one_of(
                "none", "level_and_temperature"
            ),
            cv.Optional(CONF_PROXY_UART_ID): cv.use_id(uart.UARTComponent),
            cv.Optional(CONF_TAP_UART_ID): cv.use_id(uart.UARTComponent),
            cv.Optional(CONF_CLIMATE_TEMPERATURE_SOURCE, default="supply_air"): cv.one_of(
                "return_air", "supply_air"
            ),
            cv.Optional(
                CONF_COMMUNICATION_TIMEOUT, default="90s"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_EFFICIENCY_MIN_TEMPERATURE_DIFFERENCE, default=5.0): cv.float_range(
                min=1.0, max=30.0
            ),
            cv.Optional(CONF_CLIMATE_ABSENT_FAN_MODE): _own_name(
                climate.CLIMATE_FAN_MODES, "fan mode"
            ),
            cv.Optional(CONF_CLIMATE_OFF_MODE, default=False): cv.boolean,
            cv.Optional(CONF_CLIMATE_AUTO_FAN_MODE, default=True): cv.boolean,
            cv.Optional(CONF_CLIMATE_FAN_PRESETS): _names_schema(
                CONF_BALANCE_SELECT, _own_name(climate.CLIMATE_PRESETS, "preset")
            ),
        }
    )
    .extend(uart.UART_DEVICE_SCHEMA)
    .extend(entity_schemas)
)

UART_SETTINGS = {
    "baud_rate": 9600,
    "require_rx": True,
    "require_tx": True,
    "data_bits": 8,
    "parity": "NONE",
    "stop_bits": 1,
}
validate_unit_uart = uart.final_validate_device_schema("comfoair", **UART_SETTINGS)
validate_proxy_uart = uart.final_validate_device_schema(
    "comfoair proxy_uart", uart_bus=CONF_PROXY_UART_ID, **UART_SETTINGS
)
# The tap only listens.
validate_tap_uart = uart.final_validate_device_schema(
    "comfoair tap_uart", uart_bus=CONF_TAP_UART_ID, **{**UART_SETTINGS, "require_tx": False}
)


def final_validate(config):
    """The unit, display and tap UARTs need 9600 8N1 and must differ."""
    if CONF_PROXY_UART_ID in config and config["integration_writes"] != "none":
        raise cv.Invalid(
            "The experimental proxy may not originate control writes; use the stable driver",
            path=["integration_writes"],
        )
    if CONF_PROXY_UART_ID in config and CONF_TAP_UART_ID in config:
        raise cv.Invalid(
            f"{CONF_TAP_UART_ID} is not needed with {CONF_PROXY_UART_ID}, "
            "which already receives everything the wall panel sends",
            path=[CONF_TAP_UART_ID],
        )
    for key in PANEL_OPTIONS:
        if key in config and CONF_PROXY_UART_ID not in config and CONF_TAP_UART_ID not in config:
            raise cv.Invalid(
                f"{key} needs {CONF_PROXY_UART_ID} or {CONF_TAP_UART_ID}: "
                "without them the ESP does not hear the wall panel",
                path=[key],
            )
    if CONF_SETTINGS_RESET_PASSWORD in config and CONF_SETTINGS_RESET not in config:
        raise cv.Invalid(
            f"{CONF_SETTINGS_RESET_PASSWORD} needs {CONF_SETTINGS_RESET}, the button it protects",
            path=[CONF_SETTINGS_RESET_PASSWORD],
        )
    validate_unit_uart(config)
    for key, validate in (
        (CONF_PROXY_UART_ID, validate_proxy_uart),
        (CONF_TAP_UART_ID, validate_tap_uart),
    ):
        if key not in config:
            continue
        if config[key] == config[CONF_UART_ID]:
            raise cv.Invalid(f"{key} must use a different UART than {CONF_UART_ID}", path=[key])
        validate(config)
    return config


FINAL_VALIDATE_SCHEMA = cv.All(final_validate)


async def new_entity(kind, key, config):
    """Create one of the optional entities."""
    if kind == "select":
        options = SELECT_OPTIONS[key]
        if key in OPTION_KEYS:
            offered = config.get(CONF_MODES, OPTION_KEYS[key])
            options = [config[CONF_OPTIONS][option] for option in offered]
        return await select.new_select(config, options=options)
    if kind == "number":
        return await number.new_number(
            config,
            min_value=config[CONF_MIN_VALUE],
            max_value=config[CONF_MAX_VALUE],
            step=config[CONF_STEP],
        )
    if kind == "text":
        entity = await text.new_text(config)
        cg.add(entity.set_password(config[CONF_PASSWORD]))
        return entity
    create = {
        "sensor": sensor.new_sensor,
        "binary_sensor": binary_sensor.new_binary_sensor,
        "text_sensor": text_sensor.new_text_sensor,
        "switch": switch.new_switch,
        "button": button.new_button,
    }
    return await create[kind](config)


async def add_entities(var, config):
    """Create the configured entities and hand them to the component."""
    for kind, keys in helper_comfoair.items():
        for key in keys:
            if key in config:
                entity = await new_entity(kind, key, config[key])
                cg.add(getattr(var, "set_" + key)(entity))
    for key, (names, _) in KEY_BUTTONS.items():
        if key in config:
            entity = await new_entity("button", key, config[key])
            mask = sum(1 << KEYS.index(name) for name in names)
            hold = round(config[key][CONF_HOLD_TIME].total_milliseconds / 16)
            cg.add(var.add_key_button(entity, mask, hold))
    for kind, keys in ACCESSORIES.items():
        for key in keys:
            if key in config:
                entity = await new_entity(kind, key, config[key])
                cg.add(var.set_accessory(getattr(ACCESSORY_ENUMS[kind], key.upper()), entity))


async def to_code(config):
    """Generates code"""
    if any(key in config for key in RECORDER_OPTIONS):
        cg.add_define("USE_COMFOAIR_RECORDER")
    if any(key in config for keys in ACCESSORIES.values() for key in keys):
        cg.add_define("USE_COMFOAIR_ACCESSORIES")
    var = cg.new_Pvariable(config[CONF_ID])
    cg.add(var.set_integration_raw_diagnostics(config["integration_raw_diagnostics"]))
    basic_writes = config["integration_writes"] == "level_and_temperature"
    cg.add(var.set_integration_basic_writes(basic_writes))
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)
    await climate.register_climate(var, config)
    cg.add(var.set_climate_use_supply_air(config[CONF_CLIMATE_TEMPERATURE_SOURCE] == "supply_air"))
    cg.add(var.set_communication_timeout(config[CONF_COMMUNICATION_TIMEOUT].total_milliseconds))
    cg.add(
        var.set_efficiency_min_temperature_difference(
            config[CONF_EFFICIENCY_MIN_TEMPERATURE_DIFFERENCE]
        )
    )
    if CONF_CLIMATE_ABSENT_FAN_MODE in config:
        cg.add(var.set_absent_fan_mode_name(config[CONF_CLIMATE_ABSENT_FAN_MODE]))
    cg.add(var.set_climate_off_mode(config[CONF_CLIMATE_OFF_MODE]))
    cg.add(var.set_climate_auto_fan_mode(config[CONF_CLIMATE_AUTO_FAN_MODE]))
    if presets := config.get(CONF_CLIMATE_FAN_PRESETS):
        names = (presets[key] for key in OPTION_KEYS[CONF_BALANCE_SELECT])
        cg.add(var.set_climate_fan_presets(*names))
    for key, set_uart in (
        (CONF_PROXY_UART_ID, var.set_proxy_uart_component),
        (CONF_TAP_UART_ID, var.set_tap_uart_component),
    ):
        if key in config:
            cg.add(set_uart(await cg.get_variable(config[key])))
    if mode_select := config.get(CONF_RS232_MODE_SELECT):
        cg.add(var.set_rs232_modes([RS232_MODES[mode] for mode in mode_select[CONF_MODES]]))
    await add_entities(var, config)
