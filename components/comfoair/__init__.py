"""Creates module ComfoAir"""

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import (
    binary_sensor,
    button,
    climate,
    number,
    select,
    sensor,
    text_sensor,
    uart,
)
from esphome.const import (
    CONF_DISABLED_BY_DEFAULT,
    CONF_ID,
    CONF_MAX_VALUE,
    CONF_MIN_VALUE,
    CONF_STEP,
    CONF_UART_ID,
    DEVICE_CLASS_COLD,
    DEVICE_CLASS_CONNECTIVITY,
    DEVICE_CLASS_DURATION,
    DEVICE_CLASS_EMPTY,
    DEVICE_CLASS_HEAT,
    DEVICE_CLASS_OPENING,
    DEVICE_CLASS_PROBLEM,
    DEVICE_CLASS_RUNNING,
    DEVICE_CLASS_TEMPERATURE,
    ENTITY_CATEGORY_CONFIG,
    ENTITY_CATEGORY_DIAGNOSTIC,
    ICON_FAN,
    STATE_CLASS_MEASUREMENT,
    STATE_CLASS_TOTAL_INCREASING,
    UNIT_CELSIUS,
    UNIT_HOUR,
    UNIT_MINUTE,
    UNIT_PERCENT,
    UNIT_REVOLUTIONS_PER_MINUTE,
    UNIT_SECOND,
)

comfoair_ns = cg.esphome_ns.namespace("comfoair")

# ESPHome codegen handles intentionally mirror their generated C++ class names.
# pylint: disable=invalid-name
ComfoAirComponent = comfoair_ns.class_(
    "ComfoAirComponent", climate.Climate, cg.Component, uart.UARTDevice
)
ComfoAirNumber = comfoair_ns.class_("ComfoAirNumber", number.Number)
ComfoAirSyncButton = comfoair_ns.class_("ComfoAirSyncButton", button.Button)
ComfoAirFilterResetButton = comfoair_ns.class_("ComfoAirFilterResetButton", button.Button)
ComfoAirErrorResetButton = comfoair_ns.class_("ComfoAirErrorResetButton", button.Button)
# pylint: enable=invalid-name

DEPENDENCIES = ["uart"]
AUTO_LOAD = ["sensor", "climate", "binary_sensor", "text_sensor", "select", "number", "button"]
CONF_HUB_ID = "comfoair"
CONF_PROXY_UART_ID = "proxy_uart"
CONF_CONNECTED = "connected"
CONF_CC_EASE_DISPLAY = "cc_ease_display"
CONF_CC_EASE_DISPLAY_RAW = "cc_ease_display_raw"
CONF_RESPONSE_AGE = "response_age"
CONF_COMPONENT_VERSION = "component_version"
CONF_BOOTLOADER_VERSION = "bootloader_version"
CONF_FIRMWARE_VERSION = "firmware_version"
CONF_CONNECTOR_BOARD_VERSION = "connector_board_version"
CONF_CC_EASE_VERSION = "cc_ease_version"
CONF_CC_LUXE_VERSION = "cc_luxe_version"
CONF_COMMUNICATION_TIMEOUT = "communication_timeout"
CONF_CLIMATE_TEMPERATURE_SOURCE = "climate_temperature_source"

UNIT_WEEK = "w"

ICON_AIR_FILTER = "mdi:air-filter"
ICON_ALERT = "mdi:alert-circle-outline"
ICON_COG = "mdi:cog"
ICON_FAN_SPEED = "mdi:fan-speed-2"
ICON_INFORMATION = "mdi:information-outline"
ICON_PRESENT = "mdi:checkbox-marked-circle-outline"
ICON_SUMMER = "mdi:weather-sunny"
ICON_VALVE = "mdi:valve"

CONF_TYPE = "type"
CONF_SIZE = "size"
CONF_SIZE_SELECT = "size_select"
CONF_INTAKE_FAN_SPEED = "intake_fan_speed"
CONF_EXHAUST_FAN_SPEED = "exhaust_fan_speed"
CONF_INTAKE_FAN_SPEED_RPM = "intake_fan_speed_rpm"
CONF_EXHAUST_FAN_SPEED_RPM = "exhaust_fan_speed_rpm"
CONF_VENTILATION_LEVEL = "ventilation_level"
CONF_PREHEATING_STATE = "preheating_state"
CONF_PREHEATING_ACTIVE = "preheating_active"
CONF_OUTSIDE_AIR_TEMPERATURE = "outside_air_temperature"
CONF_SUPPLY_AIR_TEMPERATURE = "supply_air_temperature"
CONF_RETURN_AIR_TEMPERATURE = "return_air_temperature"
CONF_EXHAUST_AIR_TEMPERATURE = "exhaust_air_temperature"
CONF_HEAT_RECOVERY_EFFICIENCY = "heat_recovery_efficiency"
CONF_SUPPLY_AIR_EFFICIENCY = "supply_air_efficiency"
CONF_ENTHALPY_TEMPERATURE = "enthalpy_temperature"
CONF_EWT_TEMPERATURE = "ewt_temperature"
CONF_REHEATING_TEMPERATURE = "reheating_temperature"
CONF_KITCHEN_HOOD_TEMPERATURE = "kitchen_hood_temperature"
CONF_RETURN_AIR_LEVEL = "return_air_level"
CONF_SUPPLY_AIR_LEVEL = "supply_air_level"
CONF_SUPPLY_FAN_ACTIVE = "supply_fan_active"
CONF_FILTER_STATUS = "filter_status"
CONF_FILTER_STATUS_FULL = "filter_status_full"
CONF_ERROR_STATUS = "error_status"
CONF_LAST_ERROR = "last_error"
CONF_SECOND_LAST_ERROR = "second_last_error"
CONF_THIRD_LAST_ERROR = "third_last_error"
CONF_FILTER_RESET = "filter_reset"
CONF_ERROR_RESET = "error_reset"
CONF_BYPASS_PRESENT = "bypass_present"
CONF_ENTHALPY_PRESENT = "enthalpy_present"
CONF_EWT_PRESENT = "ewt_present"
CONF_OPTIONS_PRESENT = "options_present"
CONF_FIREPLACE_PRESENT = "fireplace_present"
CONF_KITCHEN_HOOD_PRESENT = "kitchen_hood_present"
CONF_POSTHEATING_PRESENT = "postheating_present"
CONF_POSTHEATING_PWM_MODE_PRESENT = "postheating_pwm_mode_present"
CONF_PREHEATING_PRESENT = "preheating_present"
CONF_BYPASS_VALVE = "bypass_valve"
CONF_BYPASS_VALVE_OPEN = "bypass_valve_open"
CONF_BYPASS_FACTOR = "bypass_factor"
CONF_BYPASS_STEP = "bypass_step"
CONF_BYPASS_CORRECTION = "bypass_correction"
CONF_BYPASS_OPEN_HOURS = "bypass_open_hours"
CONF_MOTOR_CURRENT_BYPASS = "motor_current_bypass"
CONF_MOTOR_CURRENT_PREHEATING = "motor_current_preheating"
CONF_PREHEATING_HOURS = "preheating_hours"
CONF_PREHEATING_VALVE = "preheating_valve"
CONF_LEVEL0_HOURS = "level0_hours"
CONF_LEVEL1_HOURS = "level1_hours"
CONF_LEVEL2_HOURS = "level2_hours"
CONF_LEVEL3_HOURS = "level3_hours"
CONF_FROST_PROTECTION_ACTIVE = "frost_protection_active"
CONF_FROST_PROTECTION_HOURS = "frost_protection_hours"
CONF_FROST_PROTECTION_MINUTES = "frost_protection_minutes"
CONF_FROST_PROTECTION_LEVEL = "frost_protection_level"
CONF_FILTER_HOURS = "filter_hours"
CONF_SUMMER_MODE = "summer_mode"

CONF_P10_ACTIVE = "p10_active"
CONF_P11_ACTIVE = "p11_active"
CONF_P12_ACTIVE = "p12_active"
CONF_P13_ACTIVE = "p13_active"
CONF_P14_ACTIVE = "p14_active"
CONF_P15_ACTIVE = "p15_active"
CONF_P16_ACTIVE = "p16_active"
CONF_P17_ACTIVE = "p17_active"
CONF_P18_ACTIVE = "p18_active"
CONF_P19_ACTIVE = "p19_active"
CONF_P90_ACTIVE = "p90_active"
CONF_P91_ACTIVE = "p91_active"
CONF_P92_ACTIVE = "p92_active"
CONF_P93_ACTIVE = "p93_active"
CONF_P94_ACTIVE = "p94_active"
CONF_P95_ACTIVE = "p95_active"
CONF_P96_ACTIVE = "p96_active"
CONF_P97_ACTIVE = "p97_active"

CONF_BATHROOM_SWITCH_ON_DELAY_MINUTES = "bathroom_switch_on_delay_minutes"
CONF_BATHROOM_SWITCH_OFF_DELAY_MINUTES = "bathroom_switch_off_delay_minutes"
CONF_L1_SWITCH_OFF_DELAY_MINUTES = "l1_switch_off_delay_minutes"
CONF_BOOST_VENTILATION_MINUTES = "boost_ventilation_minutes"
CONF_FILTER_WARNING_WEEKS = "filter_warning_weeks"
CONF_RF_HIGH_TIME_SHORT_MINUTES = "rf_high_time_short_minutes"
CONF_RF_HIGH_TIME_LONG_MINUTES = "rf_high_time_long_minutes"
CONF_EXTRACTOR_HOOD_SWITCH_OFF_DELAY_MINUTES = "extractor_hood_switch_off_delay_minutes"

CONF_RETURN_AIR_LEVEL_ABSENT = "return_air_level_absent"
CONF_RETURN_AIR_LEVEL_LOW = "return_air_level_low"
CONF_RETURN_AIR_LEVEL_MEDIUM = "return_air_level_medium"
CONF_RETURN_AIR_LEVEL_HIGH = "return_air_level_high"
CONF_SUPPLY_AIR_LEVEL_ABSENT = "supply_air_level_absent"
CONF_SUPPLY_AIR_LEVEL_LOW = "supply_air_level_low"
CONF_SUPPLY_AIR_LEVEL_MEDIUM = "supply_air_level_medium"
CONF_SUPPLY_AIR_LEVEL_HIGH = "supply_air_level_high"

CONF_SYNC_FAN_LEVELS = "sync_fan_levels"

DIGITAL_INPUT_FLAGS = (
    "l1_switch_input",
    "l2_switch_input",
    "bathroom_switch_input",
    "kitchen_hood_switch_input",
    "external_filter_input",
    "heat_recovery_input",
    "bathroom_switch_2_input",
)

helper_comfoair = {
    "sensor": [
        CONF_RESPONSE_AGE,
        CONF_INTAKE_FAN_SPEED,
        CONF_EXHAUST_FAN_SPEED,
        CONF_INTAKE_FAN_SPEED_RPM,
        CONF_EXHAUST_FAN_SPEED_RPM,
        CONF_VENTILATION_LEVEL,
        CONF_OUTSIDE_AIR_TEMPERATURE,
        CONF_SUPPLY_AIR_TEMPERATURE,
        CONF_RETURN_AIR_TEMPERATURE,
        CONF_EXHAUST_AIR_TEMPERATURE,
        CONF_HEAT_RECOVERY_EFFICIENCY,
        CONF_SUPPLY_AIR_EFFICIENCY,
        CONF_ENTHALPY_TEMPERATURE,
        CONF_EWT_TEMPERATURE,
        CONF_REHEATING_TEMPERATURE,
        CONF_KITCHEN_HOOD_TEMPERATURE,
        CONF_RETURN_AIR_LEVEL,
        CONF_SUPPLY_AIR_LEVEL,
        CONF_BYPASS_VALVE,
        CONF_BYPASS_FACTOR,
        CONF_BYPASS_STEP,
        CONF_BYPASS_CORRECTION,
        CONF_BYPASS_OPEN_HOURS,
        CONF_MOTOR_CURRENT_BYPASS,
        CONF_MOTOR_CURRENT_PREHEATING,
        CONF_PREHEATING_HOURS,
        CONF_LEVEL0_HOURS,
        CONF_LEVEL1_HOURS,
        CONF_LEVEL2_HOURS,
        CONF_LEVEL3_HOURS,
        CONF_FROST_PROTECTION_HOURS,
        CONF_FROST_PROTECTION_MINUTES,
        CONF_FILTER_HOURS,
        CONF_BATHROOM_SWITCH_ON_DELAY_MINUTES,
        CONF_BATHROOM_SWITCH_OFF_DELAY_MINUTES,
        CONF_L1_SWITCH_OFF_DELAY_MINUTES,
        CONF_BOOST_VENTILATION_MINUTES,
        CONF_FILTER_WARNING_WEEKS,
        CONF_RF_HIGH_TIME_SHORT_MINUTES,
        CONF_RF_HIGH_TIME_LONG_MINUTES,
        CONF_EXTRACTOR_HOOD_SWITCH_OFF_DELAY_MINUTES,
    ],
    "binary_sensor": [
        *DIGITAL_INPUT_FLAGS,
        CONF_CONNECTED,
        CONF_BYPASS_PRESENT,
        CONF_ENTHALPY_PRESENT,
        CONF_EWT_PRESENT,
        CONF_OPTIONS_PRESENT,
        CONF_FIREPLACE_PRESENT,
        CONF_KITCHEN_HOOD_PRESENT,
        CONF_POSTHEATING_PRESENT,
        CONF_POSTHEATING_PWM_MODE_PRESENT,
        CONF_PREHEATING_PRESENT,
        CONF_BYPASS_VALVE_OPEN,
        CONF_PREHEATING_STATE,
        CONF_PREHEATING_ACTIVE,
        CONF_SUMMER_MODE,
        CONF_SUPPLY_FAN_ACTIVE,
        CONF_FROST_PROTECTION_ACTIVE,
        CONF_FILTER_STATUS_FULL,
        CONF_P10_ACTIVE,
        CONF_P11_ACTIVE,
        CONF_P12_ACTIVE,
        CONF_P13_ACTIVE,
        CONF_P14_ACTIVE,
        CONF_P15_ACTIVE,
        CONF_P16_ACTIVE,
        CONF_P17_ACTIVE,
        CONF_P18_ACTIVE,
        CONF_P19_ACTIVE,
        CONF_P90_ACTIVE,
        CONF_P91_ACTIVE,
        CONF_P92_ACTIVE,
        CONF_P93_ACTIVE,
        CONF_P94_ACTIVE,
        CONF_P95_ACTIVE,
        CONF_P96_ACTIVE,
        CONF_P97_ACTIVE,
    ],
    "text_sensor": [
        CONF_CC_EASE_DISPLAY,
        CONF_CC_EASE_DISPLAY_RAW,
        CONF_COMPONENT_VERSION,
        CONF_BOOTLOADER_VERSION,
        CONF_FIRMWARE_VERSION,
        CONF_CONNECTOR_BOARD_VERSION,
        CONF_CC_EASE_VERSION,
        CONF_CC_LUXE_VERSION,
        CONF_TYPE,
        CONF_SIZE,
        CONF_FILTER_STATUS,
        CONF_ERROR_STATUS,
        CONF_LAST_ERROR,
        CONF_SECOND_LAST_ERROR,
        CONF_THIRD_LAST_ERROR,
        CONF_FROST_PROTECTION_LEVEL,
        CONF_PREHEATING_VALVE,
    ],
    "select": [
        CONF_SIZE_SELECT,
    ],
    "number": [
        CONF_RETURN_AIR_LEVEL_ABSENT,
        CONF_RETURN_AIR_LEVEL_LOW,
        CONF_RETURN_AIR_LEVEL_MEDIUM,
        CONF_RETURN_AIR_LEVEL_HIGH,
        CONF_SUPPLY_AIR_LEVEL_ABSENT,
        CONF_SUPPLY_AIR_LEVEL_LOW,
        CONF_SUPPLY_AIR_LEVEL_MEDIUM,
        CONF_SUPPLY_AIR_LEVEL_HIGH,
    ],
    "button": [
        CONF_SYNC_FAN_LEVELS,
        CONF_FILTER_RESET,
        CONF_ERROR_RESET,
    ],
}

# This codegen handle also mirrors its generated C++ class name.
ComfoAirSizeSelect = comfoair_ns.class_(  # pylint: disable=invalid-name
    "ComfoAirSizeSelect", select.Select
)


def _measurement_schema(*, device_class=DEVICE_CLASS_EMPTY, accuracy_decimals=0, **kwargs):
    """Keep measurement defaults consistent without changing entity metadata."""
    return sensor.sensor_schema(
        device_class=device_class,
        accuracy_decimals=accuracy_decimals,
        state_class=STATE_CLASS_MEASUREMENT,
        **kwargs,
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


def _present_schema():
    """Installed-option flags from the status reply."""
    return binary_sensor.binary_sensor_schema(
        icon=ICON_PRESENT,
        entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
    )


def _parameter_active_schema():
    """Installer parameter flags (P10..P97) from the status reply."""
    return binary_sensor.binary_sensor_schema(
        icon=ICON_COG,
        entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
    )


def _validate_fan_limits(config):
    """Keep configurable UI limits inside the device's integer range."""
    if config[CONF_MIN_VALUE] >= config[CONF_MAX_VALUE]:
        raise cv.Invalid("min_value must be less than max_value")
    return config


def _fan_level_schema():
    """Device readings initialize fan levels; YAML must not override calibration."""
    return cv.All(
        number.number_schema(
            ComfoAirNumber,
            unit_of_measurement=UNIT_PERCENT,
            icon=ICON_FAN,
            entity_category=ENTITY_CATEGORY_CONFIG,
        ).extend(
            {
                cv.Optional(CONF_MIN_VALUE, default=15): cv.int_range(min=15, max=95),
                cv.Optional(CONF_MAX_VALUE, default=95): cv.int_range(min=15, max=95),
                cv.Optional(CONF_STEP, default=1): cv.int_range(min=1, max=80),
                cv.Optional(CONF_DISABLED_BY_DEFAULT, default=True): cv.boolean,
            }
        ),
        _validate_fan_limits,
    )


comfoair_sensors_schemas = cv.Schema(
    {
        **{
            cv.Optional(key): binary_sensor.binary_sensor_schema(
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC
            )
            for key in DIGITAL_INPUT_FLAGS
        },
        cv.Optional(CONF_CONNECTED): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_CONNECTIVITY,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_RESPONSE_AGE): _measurement_schema(
            device_class=DEVICE_CLASS_DURATION,
            unit_of_measurement=UNIT_SECOND,
            accuracy_decimals=1,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_CC_EASE_DISPLAY): text_sensor.text_sensor_schema(
            icon="mdi:monitor", entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_CC_EASE_DISPLAY_RAW): text_sensor.text_sensor_schema(
            icon="mdi:code-array", entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_COMPONENT_VERSION): text_sensor.text_sensor_schema(
            icon=ICON_INFORMATION,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_BOOTLOADER_VERSION): text_sensor.text_sensor_schema(
            icon=ICON_INFORMATION,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_FIRMWARE_VERSION): text_sensor.text_sensor_schema(
            icon=ICON_INFORMATION,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_CONNECTOR_BOARD_VERSION): text_sensor.text_sensor_schema(
            icon=ICON_INFORMATION,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_CC_EASE_VERSION): text_sensor.text_sensor_schema(
            icon=ICON_INFORMATION,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_CC_LUXE_VERSION): text_sensor.text_sensor_schema(
            icon=ICON_INFORMATION,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_TYPE): text_sensor.text_sensor_schema(
            icon=ICON_INFORMATION,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_SIZE): text_sensor.text_sensor_schema(
            icon=ICON_INFORMATION,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_FILTER_STATUS): text_sensor.text_sensor_schema(icon=ICON_AIR_FILTER),
        cv.Optional(CONF_ERROR_STATUS): text_sensor.text_sensor_schema(icon=ICON_ALERT),
        cv.Optional(CONF_LAST_ERROR): text_sensor.text_sensor_schema(
            icon=ICON_ALERT,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_SECOND_LAST_ERROR): text_sensor.text_sensor_schema(
            icon=ICON_ALERT,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_THIRD_LAST_ERROR): text_sensor.text_sensor_schema(
            icon=ICON_ALERT,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_FROST_PROTECTION_LEVEL): text_sensor.text_sensor_schema(
            icon=ICON_INFORMATION,
        ),
        cv.Optional(CONF_PREHEATING_VALVE): text_sensor.text_sensor_schema(icon=ICON_VALVE),
        cv.Optional(CONF_SIZE_SELECT): select.select_schema(
            ComfoAirSizeSelect,
            entity_category=ENTITY_CATEGORY_CONFIG,
        ).extend({cv.Optional(CONF_DISABLED_BY_DEFAULT, default=True): cv.boolean}),
        # Fan speeds in % and RPM. Home Assistant's speed class is for m/s or km/h.
        cv.Optional(CONF_INTAKE_FAN_SPEED): _measurement_schema(
            unit_of_measurement=UNIT_PERCENT,
            icon=ICON_FAN,
        ),
        cv.Optional(CONF_EXHAUST_FAN_SPEED): _measurement_schema(
            unit_of_measurement=UNIT_PERCENT,
            icon=ICON_FAN,
        ),
        cv.Optional(CONF_INTAKE_FAN_SPEED_RPM): _measurement_schema(
            unit_of_measurement=UNIT_REVOLUTIONS_PER_MINUTE,
            icon=ICON_FAN,
        ),
        cv.Optional(CONF_EXHAUST_FAN_SPEED_RPM): _measurement_schema(
            unit_of_measurement=UNIT_REVOLUTIONS_PER_MINUTE,
            icon=ICON_FAN,
        ),
        cv.Optional(CONF_VENTILATION_LEVEL): _measurement_schema(icon=ICON_FAN_SPEED),
        cv.Optional(CONF_OUTSIDE_AIR_TEMPERATURE): _measurement_schema(
            device_class=DEVICE_CLASS_TEMPERATURE,
            unit_of_measurement=UNIT_CELSIUS,
            accuracy_decimals=1,
        ),
        cv.Optional(CONF_SUPPLY_AIR_TEMPERATURE): _measurement_schema(
            device_class=DEVICE_CLASS_TEMPERATURE,
            unit_of_measurement=UNIT_CELSIUS,
            accuracy_decimals=1,
        ),
        cv.Optional(CONF_RETURN_AIR_TEMPERATURE): _measurement_schema(
            device_class=DEVICE_CLASS_TEMPERATURE,
            unit_of_measurement=UNIT_CELSIUS,
            accuracy_decimals=1,
        ),
        cv.Optional(CONF_EXHAUST_AIR_TEMPERATURE): _measurement_schema(
            device_class=DEVICE_CLASS_TEMPERATURE,
            unit_of_measurement=UNIT_CELSIUS,
            accuracy_decimals=1,
        ),
        cv.Optional(CONF_HEAT_RECOVERY_EFFICIENCY): _measurement_schema(
            unit_of_measurement=UNIT_PERCENT,
            accuracy_decimals=1,
            icon="mdi:heat-wave",
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_SUPPLY_AIR_EFFICIENCY): _measurement_schema(
            unit_of_measurement=UNIT_PERCENT,
            accuracy_decimals=1,
            icon="mdi:heat-wave",
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_ENTHALPY_TEMPERATURE): _measurement_schema(
            device_class=DEVICE_CLASS_TEMPERATURE,
            unit_of_measurement=UNIT_CELSIUS,
            accuracy_decimals=1,
        ),
        cv.Optional(CONF_EWT_TEMPERATURE): _measurement_schema(
            device_class=DEVICE_CLASS_TEMPERATURE,
            unit_of_measurement=UNIT_CELSIUS,
            accuracy_decimals=1,
        ),
        cv.Optional(CONF_REHEATING_TEMPERATURE): _measurement_schema(
            device_class=DEVICE_CLASS_TEMPERATURE,
            unit_of_measurement=UNIT_CELSIUS,
            accuracy_decimals=1,
        ),
        cv.Optional(CONF_KITCHEN_HOOD_TEMPERATURE): _measurement_schema(
            device_class=DEVICE_CLASS_TEMPERATURE,
            unit_of_measurement=UNIT_CELSIUS,
            accuracy_decimals=1,
        ),
        # Current fan levels (0xCE bytes 6-7) are percentages, not air volumes.
        cv.Optional(CONF_RETURN_AIR_LEVEL): _measurement_schema(
            unit_of_measurement=UNIT_PERCENT,
            icon=ICON_FAN,
        ),
        cv.Optional(CONF_SUPPLY_AIR_LEVEL): _measurement_schema(
            unit_of_measurement=UNIT_PERCENT,
            icon=ICON_FAN,
        ),
        # Bypass control values (0xE0) are unitless controller numbers.
        cv.Optional(CONF_BYPASS_FACTOR): _measurement_schema(
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_BYPASS_STEP): _measurement_schema(
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_BYPASS_CORRECTION): _measurement_schema(
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_BYPASS_OPEN_HOURS): _hours_counter_schema(),
        cv.Optional(CONF_MOTOR_CURRENT_BYPASS): _measurement_schema(
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_MOTOR_CURRENT_PREHEATING): _measurement_schema(
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_PREHEATING_HOURS): _hours_counter_schema(),
        cv.Optional(CONF_LEVEL0_HOURS): _hours_counter_schema(),
        cv.Optional(CONF_LEVEL1_HOURS): _hours_counter_schema(),
        cv.Optional(CONF_LEVEL2_HOURS): _hours_counter_schema(),
        cv.Optional(CONF_LEVEL3_HOURS): _hours_counter_schema(),
        cv.Optional(CONF_FROST_PROTECTION_HOURS): _hours_counter_schema(),
        cv.Optional(CONF_FROST_PROTECTION_MINUTES): _minutes_schema(),
        cv.Optional(CONF_FILTER_HOURS): _hours_counter_schema(icon=ICON_AIR_FILTER),
        cv.Optional(CONF_BYPASS_VALVE): _measurement_schema(
            unit_of_measurement=UNIT_PERCENT,
            icon=ICON_VALVE,
        ),
        cv.Optional(CONF_BATHROOM_SWITCH_ON_DELAY_MINUTES): _minutes_schema(),
        cv.Optional(CONF_BATHROOM_SWITCH_OFF_DELAY_MINUTES): _minutes_schema(),
        cv.Optional(CONF_L1_SWITCH_OFF_DELAY_MINUTES): _minutes_schema(),
        cv.Optional(CONF_BOOST_VENTILATION_MINUTES): _minutes_schema(),
        cv.Optional(CONF_FILTER_WARNING_WEEKS): _measurement_schema(
            unit_of_measurement=UNIT_WEEK,
            icon=ICON_AIR_FILTER,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_RF_HIGH_TIME_SHORT_MINUTES): _minutes_schema(),
        cv.Optional(CONF_RF_HIGH_TIME_LONG_MINUTES): _minutes_schema(),
        cv.Optional(CONF_EXTRACTOR_HOOD_SWITCH_OFF_DELAY_MINUTES): _minutes_schema(),
        cv.Optional(CONF_FROST_PROTECTION_ACTIVE): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_COLD,
        ),
        cv.Optional(CONF_BYPASS_PRESENT): _present_schema(),
        cv.Optional(CONF_ENTHALPY_PRESENT): _present_schema(),
        cv.Optional(CONF_EWT_PRESENT): _present_schema(),
        cv.Optional(CONF_OPTIONS_PRESENT): _present_schema(),
        cv.Optional(CONF_FIREPLACE_PRESENT): _present_schema(),
        cv.Optional(CONF_KITCHEN_HOOD_PRESENT): _present_schema(),
        cv.Optional(CONF_POSTHEATING_PRESENT): _present_schema(),
        cv.Optional(CONF_POSTHEATING_PWM_MODE_PRESENT): _present_schema(),
        cv.Optional(CONF_PREHEATING_PRESENT): _present_schema(),
        cv.Optional(CONF_BYPASS_VALVE_OPEN): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_OPENING,
            icon=ICON_VALVE,
        ),
        cv.Optional(CONF_FILTER_STATUS_FULL): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_PROBLEM,
            icon=ICON_AIR_FILTER,
        ),
        cv.Optional(CONF_PREHEATING_STATE): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_HEAT,
        ),
        cv.Optional(CONF_PREHEATING_ACTIVE): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_HEAT,
        ),
        cv.Optional(CONF_SUMMER_MODE): binary_sensor.binary_sensor_schema(
            icon=ICON_SUMMER,
        ),
        cv.Optional(CONF_SUPPLY_FAN_ACTIVE): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_RUNNING,
            icon=ICON_FAN,
        ),
        cv.Optional(CONF_P10_ACTIVE): _parameter_active_schema(),
        cv.Optional(CONF_P11_ACTIVE): _parameter_active_schema(),
        cv.Optional(CONF_P12_ACTIVE): _parameter_active_schema(),
        cv.Optional(CONF_P13_ACTIVE): _parameter_active_schema(),
        cv.Optional(CONF_P14_ACTIVE): _parameter_active_schema(),
        cv.Optional(CONF_P15_ACTIVE): _parameter_active_schema(),
        cv.Optional(CONF_P16_ACTIVE): _parameter_active_schema(),
        cv.Optional(CONF_P17_ACTIVE): _parameter_active_schema(),
        cv.Optional(CONF_P18_ACTIVE): _parameter_active_schema(),
        cv.Optional(CONF_P19_ACTIVE): _parameter_active_schema(),
        cv.Optional(CONF_P90_ACTIVE): _parameter_active_schema(),
        cv.Optional(CONF_P91_ACTIVE): _parameter_active_schema(),
        cv.Optional(CONF_P92_ACTIVE): _parameter_active_schema(),
        cv.Optional(CONF_P93_ACTIVE): _parameter_active_schema(),
        cv.Optional(CONF_P94_ACTIVE): _parameter_active_schema(),
        cv.Optional(CONF_P95_ACTIVE): _parameter_active_schema(),
        cv.Optional(CONF_P96_ACTIVE): _parameter_active_schema(),
        cv.Optional(CONF_P97_ACTIVE): _parameter_active_schema(),
        cv.Optional(CONF_RETURN_AIR_LEVEL_ABSENT): _fan_level_schema(),
        cv.Optional(CONF_RETURN_AIR_LEVEL_LOW): _fan_level_schema(),
        cv.Optional(CONF_RETURN_AIR_LEVEL_MEDIUM): _fan_level_schema(),
        cv.Optional(CONF_RETURN_AIR_LEVEL_HIGH): _fan_level_schema(),
        cv.Optional(CONF_SUPPLY_AIR_LEVEL_ABSENT): _fan_level_schema(),
        cv.Optional(CONF_SUPPLY_AIR_LEVEL_LOW): _fan_level_schema(),
        cv.Optional(CONF_SUPPLY_AIR_LEVEL_MEDIUM): _fan_level_schema(),
        cv.Optional(CONF_SUPPLY_AIR_LEVEL_HIGH): _fan_level_schema(),
        cv.Optional(CONF_SYNC_FAN_LEVELS): button.button_schema(
            ComfoAirSyncButton,
            icon="mdi:sync",
            entity_category=ENTITY_CATEGORY_CONFIG,
        ).extend(),
        cv.Optional(CONF_FILTER_RESET): button.button_schema(
            ComfoAirFilterResetButton,
            icon="mdi:air-filter",
            entity_category=ENTITY_CATEGORY_CONFIG,
        ),
        cv.Optional(CONF_ERROR_RESET): button.button_schema(
            ComfoAirErrorResetButton,
            icon="mdi:alert-circle-check",
            entity_category=ENTITY_CATEGORY_CONFIG,
        ),
    }
)

CONFIG_SCHEMA = (
    climate.climate_schema(ComfoAirComponent, icon="mdi:hvac")
    .extend(
        {
            cv.Optional(CONF_PROXY_UART_ID): cv.use_id(uart.UARTComponent),
            cv.Optional(CONF_CLIMATE_TEMPERATURE_SOURCE, default="return_air"): cv.one_of(
                "return_air", "supply_air"
            ),
            cv.Optional(
                CONF_COMMUNICATION_TIMEOUT, default="90s"
            ): cv.positive_time_period_milliseconds,
        }
    )
    .extend(uart.UART_DEVICE_SCHEMA)
    .extend(comfoair_sensors_schemas)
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


def final_validate(config):
    """The unit UART and the optional display UART need 9600 8N1 and must differ."""
    validate_unit_uart(config)
    if CONF_PROXY_UART_ID in config:
        if config[CONF_PROXY_UART_ID] == config[CONF_UART_ID]:
            raise cv.Invalid(
                f"{CONF_PROXY_UART_ID} must use a different UART than {CONF_UART_ID}",
                path=[CONF_PROXY_UART_ID],
            )
        validate_proxy_uart(config)
    return config


FINAL_VALIDATE_SCHEMA = cv.All(final_validate)


def _add_digital_input_define(config):
    """Compile the passive observer only when an input flag is configured."""
    if any(key in config for key in DIGITAL_INPUT_FLAGS):
        cg.add_define("USE_COMFOAIR_DIGITAL_INPUTS")


async def to_code(config):
    """Generates code"""
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)
    await climate.register_climate(var, config)
    cg.add(var.set_climate_use_supply_air(config[CONF_CLIMATE_TEMPERATURE_SOURCE] == "supply_air"))
    cg.add(var.set_communication_timeout(config[CONF_COMMUNICATION_TIMEOUT].total_milliseconds))
    if CONF_CC_EASE_DISPLAY in config or CONF_CC_EASE_DISPLAY_RAW in config:
        cg.add_define("USE_COMFOAIR_CC_EASE_DISPLAY")
    _add_digital_input_define(config)
    paren = await cg.get_variable(config[CONF_UART_ID])
    cg.add(var.set_uart_component(paren))
    if CONF_PROXY_UART_ID in config:
        proxy_uart = await cg.get_variable(config[CONF_PROXY_UART_ID])
        cg.add(var.set_proxy_uart_component(proxy_uart))
    for k, values in helper_comfoair.items():
        for v in values:
            if v not in config:
                continue
            sens = None
            if k == "sensor":
                sens = await sensor.new_sensor(config[v])
            elif k == "binary_sensor":
                sens = await binary_sensor.new_binary_sensor(config[v])
            elif k == "text_sensor":
                sens = await text_sensor.new_text_sensor(config[v])
            elif k == "select":
                sens = await select.new_select(config[v], options=["Large", "Small"])
            elif k == "number":
                sens = await number.new_number(
                    config[v],
                    min_value=config[v][CONF_MIN_VALUE],
                    max_value=config[v][CONF_MAX_VALUE],
                    step=config[v][CONF_STEP],
                )
            elif k == "button":
                sens = await button.new_button(config[v])
            if sens is not None:
                func = getattr(var, "set_" + v)
                cg.add(func(sens))
