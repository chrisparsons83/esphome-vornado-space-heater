import esphome.codegen as cg
from esphome.components import sensor
import esphome.config_validation as cv
from esphome.const import (
    DEVICE_CLASS_DURATION,
    DEVICE_CLASS_TEMPERATURE,
    STATE_CLASS_MEASUREMENT,
    UNIT_HOUR,
)

from . import CONF_VORNADO_HEATER_ID, VornadoHeater

CONF_DISPLAY_TEMPERATURE = "display_temperature"
CONF_HEATER_TIMER = "heater_timer"

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_VORNADO_HEATER_ID): cv.use_id(VornadoHeater),
        cv.Optional(CONF_DISPLAY_TEMPERATURE): sensor.sensor_schema(
            # The Display is in °F (its °C mode is never used)
            unit_of_measurement="°F",
            device_class=DEVICE_CLASS_TEMPERATURE,
            state_class=STATE_CLASS_MEASUREMENT,
            accuracy_decimals=0,
        ),
        cv.Optional(CONF_HEATER_TIMER): sensor.sensor_schema(
            unit_of_measurement=UNIT_HOUR,
            device_class=DEVICE_CLASS_DURATION,
            accuracy_decimals=0,
            icon="mdi:timer-outline",
        ),
    }
)


async def to_code(config):
    hub = await cg.get_variable(config[CONF_VORNADO_HEATER_ID])
    if conf := config.get(CONF_DISPLAY_TEMPERATURE):
        cg.add(hub.set_display_temperature_sensor(await sensor.new_sensor(conf)))
    if conf := config.get(CONF_HEATER_TIMER):
        cg.add(hub.set_heater_timer_sensor(await sensor.new_sensor(conf)))
