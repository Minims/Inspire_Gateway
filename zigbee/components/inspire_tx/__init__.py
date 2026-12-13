import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components.zephyr import zephyr_add_prj_conf
from esphome.const import CONF_ID

DEPENDENCIES = ["nrf52", "zigbee"]
InspireTx = cg.esphome_ns.namespace("inspire_tx").class_("InspireTx", cg.Component)
CONFIG_SCHEMA = cv.Schema({cv.GenerateID(): cv.declare_id(InspireTx)}).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    zephyr_add_prj_conf("NRF_802154_SL", True)
    zephyr_add_prj_conf("MPSL_TIMESLOT_SESSION_COUNT", 1)
    await cg.register_component(cg.new_Pvariable(config[CONF_ID]), config)
