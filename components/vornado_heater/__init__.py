"""Reads the Vornado heater's Display from the camera (ADR 0001) and controls the
Heater over IR."""

import esphome.codegen as cg
from esphome.components import datetime, number, time
from esphome.components.esp32 import add_idf_component
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_TIME_ID

DEPENDENCIES = ["datetime", "esp32", "esp32_camera", "number", "psram", "time"]
AUTO_LOAD = ["binary_sensor", "button", "climate", "sensor", "text_sensor"]

CONF_VORNADO_HEATER_ID = "vornado_heater_id"
CONF_REGION_MAP = "region_map"
CONF_EARLIEST_ON = "earliest_on"
CONF_LATEST_OFF = "latest_off"
CONF_REGION_OFFSET_X = "region_offset_x"
CONF_REGION_OFFSET_Y = "region_offset_y"

SEGMENTS = ("a", "b", "c", "d", "e", "f", "g")

vornado_heater_ns = cg.esphome_ns.namespace("vornado_heater")
VornadoHeater = vornado_heater_ns.class_("VornadoHeater", cg.Component)
RegionMap = vornado_heater_ns.struct("RegionMap")


def _region(value):
    """A rectangle of the frame and its threshold: [x, y, width, height, threshold]."""
    if not isinstance(value, list) or len(value) != 5:
        raise cv.Invalid("A region is [x, y, width, height, threshold]")
    x, y, width, height, threshold = value
    return [
        cv.positive_int(x),
        cv.positive_int(y),
        cv.positive_not_null_int(width),
        cv.positive_not_null_int(height),
        cv.uint8_t(threshold),
    ]


def _regions(count):
    return cv.All([_region], cv.Length(min=count, max=count))


DIGIT_SCHEMA = cv.Schema({cv.Required(segment): _region for segment in SEGMENTS})
TEMPERATURE_SCHEMA = cv.Schema(
    {cv.Required("tens"): DIGIT_SCHEMA, cv.Required("ones"): DIGIT_SCHEMA}
)
# The tens digit only has segments b and c (it shows 1 or nothing)
HEATER_TIMER_SCHEMA = cv.Schema(
    {
        cv.Required("tens"): cv.Schema(
            {cv.Required("b"): _region, cv.Required("c"): _region}
        ),
        cv.Required("ones"): DIGIT_SCHEMA,
    }
)

# Mirrors the RegionMap struct in display_decoder.h
REGION_MAP_SCHEMA = cv.Schema(
    {
        cv.Required("backlight"): _regions(3),
        cv.Required("blank_ceiling"): cv.uint8_t,
        cv.Required("alignment"): _regions(3),
        cv.Required("left_edge"): _region,
        cv.Required("glare"): cv.uint8_t,
        cv.Required("display_temperature"): TEMPERATURE_SCHEMA,
        cv.Required("set_temperature"): TEMPERATURE_SCHEMA,
        cv.Required("heater_timer"): HEATER_TIMER_SCHEMA,
        cv.Required("high_heat"): _region,
        cv.Required("low_heat"): _region,
        cv.Required("fan_only"): _region,
    }
)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(VornadoHeater),
        cv.Required(CONF_REGION_MAP): REGION_MAP_SCHEMA,
        # The clock the window and Last Problem go by
        cv.GenerateID(CONF_TIME_ID): cv.use_id(time.RealTimeClock),
        # The window the Heater may run in
        cv.Required(CONF_EARLIEST_ON): cv.use_id(datetime.TimeEntity),
        cv.Required(CONF_LATEST_OFF): cv.use_id(datetime.TimeEntity),
        # Where the Display's regions sit, moved as a whole (ADR 0001), in pixels
        cv.Required(CONF_REGION_OFFSET_X): cv.use_id(number.Number),
        cv.Required(CONF_REGION_OFFSET_Y): cv.use_id(number.Number),
    }
).extend(cv.COMPONENT_SCHEMA)


def _region_initializer(region):
    return cg.ArrayInitializer(*region)


def _std_array(items):
    # A std::array of aggregates needs both pairs of braces
    return cg.ArrayInitializer(cg.ArrayInitializer(*items))


def _digit(digit):
    return _std_array([_region_initializer(digit[segment]) for segment in SEGMENTS])


def _temperature(field):
    return _std_array([_digit(field["tens"]), _digit(field["ones"])])


def _region_map(config):
    timer = config["heater_timer"]
    # In the struct's order, as designated initializers must be
    return cg.StructInitializer(
        RegionMap,
        ("backlight", _std_array([_region_initializer(r) for r in config["backlight"]])),
        ("blank_ceiling", config["blank_ceiling"]),
        ("alignment", _std_array([_region_initializer(r) for r in config["alignment"]])),
        ("left_edge", _region_initializer(config["left_edge"])),
        ("glare", config["glare"]),
        ("display_temperature", _temperature(config["display_temperature"])),
        ("set_temperature", _temperature(config["set_temperature"])),
        (
            "heater_timer_tens",
            _std_array([_region_initializer(timer["tens"][segment]) for segment in ("b", "c")]),
        ),
        ("heater_timer_ones", _digit(timer["ones"])),
        ("high_heat", _region_initializer(config["high_heat"])),
        ("low_heat", _region_initializer(config["low_heat"])),
        ("fan_only", _region_initializer(config["fan_only"])),
    )


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(var.set_region_map(_region_map(config[CONF_REGION_MAP])))
    cg.add(var.set_time(await cg.get_variable(config[CONF_TIME_ID])))
    cg.add(var.set_earliest_on(await cg.get_variable(config[CONF_EARLIEST_ON])))
    cg.add(var.set_latest_off(await cg.get_variable(config[CONF_LATEST_OFF])))
    cg.add(var.set_region_offset_x(await cg.get_variable(config[CONF_REGION_OFFSET_X])))
    cg.add(var.set_region_offset_y(await cg.get_variable(config[CONF_REGION_OFFSET_Y])))
    add_idf_component(name="espressif/esp_new_jpeg", ref="1.0.2")
