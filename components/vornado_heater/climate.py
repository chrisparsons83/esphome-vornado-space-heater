"""The Heater as one thermostat-style climate entity."""

import esphome.codegen as cg
from esphome.components import button, climate, sensor
import esphome.config_validation as cv
from esphome.const import UNIT_FAHRENHEIT

from . import CONF_VORNADO_HEATER_ID, VornadoHeater, vornado_heater_ns

CONF_SHED_SENSOR_TEMPERATURE = "shed_sensor_temperature"
# The Heater's remote buttons the controller presses
BUTTONS = ("power", "mode", "up", "down", "timer")

VornadoClimate = vornado_heater_ns.class_("VornadoClimate", climate.Climate)

CONFIG_SCHEMA = climate.climate_schema(
    VornadoClimate,
    # The Heater only ever works in °F (its °C mode is never used)
    fixed_temperature_unit=UNIT_FAHRENHEIT,
).extend(
    {
        cv.GenerateID(CONF_VORNADO_HEATER_ID): cv.use_id(VornadoHeater),
        # In °C, as ESPHome's temperature sensors are
        cv.Required(CONF_SHED_SENSOR_TEMPERATURE): cv.use_id(sensor.Sensor),
        **{
            cv.Required(f"{name}_button"): cv.use_id(button.Button)
            for name in BUTTONS
        },
    }
)


async def to_code(config):
    hub = await cg.get_variable(config[CONF_VORNADO_HEATER_ID])
    var = await climate.new_climate(config)
    await cg.register_parented(var, hub)
    cg.add(hub.set_climate(var))
    cg.add(
        hub.set_shed_sensor_temperature_sensor(
            await cg.get_variable(config[CONF_SHED_SENSOR_TEMPERATURE])
        )
    )
    for name in BUTTONS:
        press = await cg.get_variable(config[f"{name}_button"])
        cg.add(getattr(hub, f"set_{name}_button")(press))
