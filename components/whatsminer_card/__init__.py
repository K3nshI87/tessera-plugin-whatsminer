"""Whatsminer Card ESPHome registration, using Tessera's manifest and translations."""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import smart_display
from esphome.const import CONF_ID

DEPENDENCIES = ["smart_display"]
whatsminer_card_ns = cg.esphome_ns.namespace("whatsminer_card")
WhatsminerCard = whatsminer_card_ns.class_("WhatsminerCard", cg.Component)
CONFIG_SCHEMA = cv.Schema({cv.GenerateID(): cv.declare_id(WhatsminerCard)}).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await smart_display.register_plugin(var, __file__)
