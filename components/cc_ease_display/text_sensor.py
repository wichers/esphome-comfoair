"""Expose the CC Ease display payload as one text sensor."""

import esphome.codegen as cg
import esphome.config_validation as cv
import esphome.final_validate as fv
from esphome.components import text_sensor, uart
from esphome.const import (
    CONF_DEBUG,
    CONF_DUMMY_RECEIVER,
    CONF_FLOW_CONTROL_PIN,
    CONF_TX_PIN,
    CONF_UART_ID,
)

DEPENDENCIES = ["uart"]

CcEaseDisplay = cg.esphome_ns.namespace("cc_ease_display").class_(  # pylint: disable=invalid-name
    "CcEaseDisplay", text_sensor.TextSensor, cg.Component, uart.UARTDevice
)

CONFIG_SCHEMA = (
    text_sensor.text_sensor_schema(CcEaseDisplay, icon="mdi:monitor")
    .extend(cv.COMPONENT_SCHEMA)
    .extend(uart.UART_DEVICE_SCHEMA)
)

validate_uart = uart.final_validate_device_schema(
    "cc_ease_display", baud_rate=9600, require_rx=True, data_bits=8, parity="NONE", stop_bits=1
)


def validate_receive_only(config):
    """The monitor must not be assigned to a UART with a transmit pin."""
    full_config = fv.full_config.get()
    uart_path = full_config.get_path_for_id(config[CONF_UART_ID])[:-1]
    uart_config = full_config.get_config_for_path(uart_path)
    for key in (CONF_TX_PIN, CONF_FLOW_CONTROL_PIN):
        if key in uart_config:
            raise cv.Invalid(
                f"cc_ease_display requires a receive-only UART: remove {key}", path=[CONF_UART_ID]
            )
    if uart_config.get(CONF_DEBUG, {}).get(CONF_DUMMY_RECEIVER):
        raise cv.Invalid(
            "cc_ease_display reads the UART itself: turn off dummy_receiver", path=[CONF_UART_ID]
        )
    return config


FINAL_VALIDATE_SCHEMA = cv.All(validate_receive_only, validate_uart)


async def to_code(config):
    """Register the text sensor with its receive-only UART."""
    var = await text_sensor.new_text_sensor(config)
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)
