from esphome.automation import parent_ref
import esphome.codegen as cg
from esphome.components import binary_sensor
import esphome.config_validation as cv
from esphome.const import CONF_CHANNEL
from esphome.types import ConfigType

from .. import (
    CONF_NEOKEY1X4_ID,
    KEYS_PUBLISHER,
    PRESSED,
    NeoKey1x4Component,
    neokey1x4_ns,
    validate_channel,
)

DEPENDENCIES = ["neokey1x4"]

CONFIG_SCHEMA = binary_sensor.binary_sensor_schema().extend(
    {
        cv.GenerateID(CONF_NEOKEY1X4_ID): cv.use_id(NeoKey1x4Component),
        cv.Required(CONF_CHANNEL): validate_channel,
    }
)


async def to_code(config: ConfigType) -> None:
    var = await binary_sensor.new_binary_sensor(config)
    hub = await cg.get_variable(config[CONF_NEOKEY1X4_ID])
    KEYS_PUBLISHER.add(
        hub, neokey1x4_ns.publish_key(parent_ref(var), PRESSED, config[CONF_CHANNEL])
    )
