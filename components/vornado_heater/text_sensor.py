import esphome.codegen as cg
from esphome.components import text_sensor
import esphome.config_validation as cv
from esphome.const import ENTITY_CATEGORY_DIAGNOSTIC

from . import CONF_VORNADO_HEATER_ID, VornadoHeater

CONF_LAST_PROBLEM = "last_problem"

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_VORNADO_HEATER_ID): cv.use_id(VornadoHeater),
        cv.Optional(CONF_LAST_PROBLEM): text_sensor.text_sensor_schema(
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            icon="mdi:alert-circle-outline",
        ),
    }
)


async def to_code(config):
    hub = await cg.get_variable(config[CONF_VORNADO_HEATER_ID])
    if conf := config.get(CONF_LAST_PROBLEM):
        cg.add(
            hub.set_last_problem_text_sensor(await text_sensor.new_text_sensor(conf))
        )
