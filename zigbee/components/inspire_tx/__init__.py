import json
import re
import unicodedata
from pathlib import Path

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components.zephyr import zephyr_add_prj_conf
from esphome.components.zigbee import consume_endpoint
from esphome.components.zigbee.const import ZigbeeComponent
from esphome.components.zigbee.const_zephyr import CONF_ZIGBEE_ID
from esphome.components.zigbee.zigbee_zephyr import (
    ZigbeeClusterDesc,
    get_slot_index,
    zigbee_new_cluster_list,
    zigbee_register_ep,
)
from esphome.const import CONF_ID
from esphome.core import CORE
from esphome.helpers import copy_file_if_changed, write_file_if_changed

DEPENDENCIES = ["nrf52", "zigbee"]
InspireTx = cg.esphome_ns.namespace("inspire_tx").class_("InspireTx", cg.Component)


def validate_lamps(lamps):
    names = set()
    for lamp in lamps:
        ascii_name = unicodedata.normalize("NFKD", lamp["name"]).encode("ascii", "ignore").decode()
        name = re.sub("[^a-z0-9]+", "_", ascii_name.lower()).strip("_")
        if not name or name in names:
            raise cv.Invalid("Choose two distinct lamp names")
        names.add(name)
        lamp["name"] = name
        if not re.fullmatch("[0-9a-fA-F]{10}", lamp["address"]):
            raise cv.Invalid("RF address must contain 10 hexadecimal digits")
        if not re.fullmatch("[0-9a-fA-F]{8}", lamp["remote_id"]):
            raise cv.Invalid("Remote ID must contain 8 hexadecimal digits")
        if "frequency" in lamp:
            mhz = lamp["frequency"] / 1_000_000
            if not mhz.is_integer() or not 2400 <= mhz <= 2483:
                raise cv.Invalid("Use a whole MHz value between 2400 MHz and 2483 MHz")
    return lamps


LAMP_SCHEMA = cv.All(
    cv.Schema({
        cv.Required("name"): cv.string_strict,
        cv.Required("remote_id"): cv.string_strict,
        cv.Required("address"): cv.string_strict,
        cv.Optional("channel"): cv.int_range(min=0, max=83),
        cv.Optional("frequency"): cv.frequency,
    }),
    cv.has_exactly_one_key("channel", "frequency"),
)
CONFIG_SCHEMA = cv.All(
    cv.Schema({
        cv.GenerateID(): cv.declare_id(InspireTx),
        cv.Required(CONF_ZIGBEE_ID): cv.use_id(ZigbeeComponent),
        cv.Required("lamps"): cv.All(cv.ensure_list(LAMP_SCHEMA), cv.Length(min=2, max=2), validate_lamps),
    }).extend(cv.COMPONENT_SCHEMA),
    consume_endpoint,
    consume_endpoint,
)


async def to_code(config):
    zephyr_add_prj_conf("NRF_802154_SL", True)
    zephyr_add_prj_conf("MPSL_TIMESLOT_SESSION_COUNT", 1)
    zb = await cg.get_variable(config[CONF_ZIGBEE_ID])
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    names = [lamp["name"] for lamp in config["lamps"]]
    zigbee_dir = Path(__file__).resolve().parents[2]
    protocols = zigbee_dir.parent / "nRF52840" / "src" / "protocols"
    for header in (
        "alex_remotes_frames.h",
        "long_frame_actions.h",
        "long_frame_press_filter.h",
        "protocol_interface.h",
        "2ano4_25w2r4g.h",
    ):
        copy_file_if_changed(protocols / header, CORE.relative_src_path(header))
    converter = (zigbee_dir / "inspire-duo.mjs").read_text(encoding="utf-8")
    write_file_if_changed(
        CORE.relative_build_path("inspire-duo.mjs"),
        re.sub(r"^const names = .*;$", f"const names = {json.dumps(names)};", converter, flags=re.M),
    )
    for index, lamp in enumerate(config["lamps"]):
        name = f"inspire_lamp_{index}"
        if get_slot_index() != index:
            raise cv.Invalid("Inspire-Duo requires Zigbee endpoints 1 and 2")
        cg.add_global(cg.RawExpression(f"INSPIRE_LIGHT_ATTRIBUTES({name})"))
        cluster_list, clusters = zigbee_new_cluster_list(
            f"{name}_clusters",
            [
                ZigbeeClusterDesc("ZB_ZCL_CLUSTER_ID_ON_OFF", f"{name}::power"),
                ZigbeeClusterDesc("ZB_ZCL_CLUSTER_ID_LEVEL_CONTROL", f"{name}::level"),
                ZigbeeClusterDesc("ZB_ZCL_CLUSTER_ID_COLOR_CONTROL", f"{name}::color"),
            ],
        )
        # HA Color Temperature Light
        zigbee_register_ep(f"{name}_ep", cluster_list, 3, clusters, index, "0x010C")
        channel = lamp["channel"] if "channel" in lamp else int(lamp["frequency"] / 1_000_000) - 2400
        remote = ", ".join(map(str, bytes.fromhex(lamp["remote_id"])))
        address = ", ".join(map(str, bytes.fromhex(lamp["address"])))
        profile = cg.RawExpression(f"inspire_tx::Profile{{{{{remote}}}, {{{address}}}, {channel}}}")
        cg.add(var.bind_light(zb, cg.RawExpression(f"{name}_ep"), profile))
