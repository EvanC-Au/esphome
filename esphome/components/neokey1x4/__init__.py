from esphome import pins
import esphome.codegen as cg
from esphome.components import i2c
import esphome.config_validation as cv
from esphome.const import CONF_INTERRUPT_PIN
from esphome.types import ConfigType

CODEOWNERS = ["@EvanC-Au"]
DEPENDENCIES = ["i2c"]
DOMAIN = "neokey1x4"
MULTI_CONF = True

CONF_NEOKEY1X4_ID = "neokey1x4_id"

NUM_KEYS = 4

neokey1x4_ns = cg.esphome_ns.namespace("neokey1x4")
NeoKey1x4Component = neokey1x4_ns.class_(
    "NeoKey1x4Component", cg.Component, i2c.I2CDevice
)

# Publishes the key binary sensors each time the hub reads the keys
KEYS_PUBLISHER = cg.HubFunction(
    "keys",
    cg.void,
    [(cg.uint8, "pressed")],
    define="USE_NEOKEY1X4_KEYS_PUBLISHER",
)
PRESSED = KEYS_PUBLISHER.param("pressed")

# Shared by the platforms, which each handle one key
validate_channel = cv.int_range(min=0, max=NUM_KEYS - 1)

CONFIG_SCHEMA = (
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(NeoKey1x4Component),
            cv.Optional(CONF_INTERRUPT_PIN): pins.internal_gpio_input_pullup_pin_schema,
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
    .extend(i2c.i2c_device_schema(0x30))
)


async def to_code(config: ConfigType) -> None:
    var = await i2c.new_i2c_component(config)
    await cg.add_pin(var.set_interrupt_pin, config.get(CONF_INTERRUPT_PIN))
