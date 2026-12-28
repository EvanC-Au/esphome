import esphome.codegen as cg
from esphome.components import light
import esphome.config_validation as cv
from esphome.const import CONF_CHANNEL
from esphome.types import ConfigType

from .. import CONF_NEOKEY1X4_ID, NeoKey1x4Component, neokey1x4_ns, validate_channel

DEPENDENCIES = ["neokey1x4"]

NeoKey1x4Light = neokey1x4_ns.class_("NeoKey1x4Light", light.LightOutput)

CONFIG_SCHEMA = light.light_schema(NeoKey1x4Light, light.LightType.RGB).extend(
    {
        cv.GenerateID(CONF_NEOKEY1X4_ID): cv.use_id(NeoKey1x4Component),
        cv.Required(CONF_CHANNEL): validate_channel,
    }
)


async def to_code(config: ConfigType) -> None:
    hub = await cg.get_variable(config[CONF_NEOKEY1X4_ID])
    await light.new_light(config, hub, config[CONF_CHANNEL])
