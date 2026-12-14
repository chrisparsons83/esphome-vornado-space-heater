import esphome.codegen as cg
from esphome.components import binary_sensor
import esphome.config_validation as cv
from esphome.const import ENTITY_CATEGORY_DIAGNOSTIC

from . import CONF_VORNADO_HEATER_ID, VornadoHeater

CONF_DISPLAY_LIT = "display_lit"
CONF_DISPLAY_READABLE = "display_readable"

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_VORNADO_HEATER_ID): cv.use_id(VornadoHeater),
        cv.Optional(CONF_DISPLAY_LIT): binary_sensor.binary_sensor_schema(
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_DISPLAY_READABLE): binary_sensor.binary_sensor_schema(
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
    }
)


async def to_code(config):
    hub = await cg.get_variable(config[CONF_VORNADO_HEATER_ID])
    if conf := config.get(CONF_DISPLAY_LIT):
        sens = await binary_sensor.new_binary_sensor(conf)
        cg.add(hub.set_display_lit_binary_sensor(sens))
    if conf := config.get(CONF_DISPLAY_READABLE):
        sens = await binary_sensor.new_binary_sensor(conf)
        cg.add(hub.set_display_readable_binary_sensor(sens))
