#pragma once
#include "esphome/components/zigbee/zigbee_zephyr.h"
#include "commands.h"

// ZBOSS declares its level transition context with a fixed name. Isolate each lamp.
#define INSPIRE_LIGHT_ATTRIBUTES(name) \
  namespace name { \
  zb_bool_t on = ZB_FALSE; \
  zb_uint8_t brightness = 127, mode = 2, enhanced_mode = 2, options = 1, primaries = 0; \
  zb_uint16_t remaining = 0, color_remaining = 0, temperature = 262, capabilities = 0x10; \
  zb_uint16_t cold = esphome::inspire_tx::cold_mireds, warm = esphome::inspire_tx::warm_mireds; \
  ZB_ZCL_DECLARE_ON_OFF_ATTRIB_LIST(power, &on); \
  ZB_ZCL_DECLARE_LEVEL_CONTROL_ATTRIB_LIST(level, &brightness, &remaining); \
  ZB_ZCL_START_DECLARE_ATTRIB_LIST_CLUSTER_REVISION(color, ZB_ZCL_COLOR_CONTROL) \
    ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_COLOR_CONTROL_REMAINING_TIME_ID, &color_remaining) \
    ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_COLOR_CONTROL_COLOR_TEMPERATURE_ID, &temperature) \
    ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_COLOR_CONTROL_COLOR_MODE_ID, &mode) \
    ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_COLOR_CONTROL_OPTIONS_ID, &options) \
    ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_COLOR_CONTROL_NUMBER_OF_PRIMARIES_ID, &primaries) \
    ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_COLOR_CONTROL_ENHANCED_COLOR_MODE_ID, &enhanced_mode) \
    ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_COLOR_CONTROL_COLOR_CAPABILITIES_ID, &capabilities) \
    ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_COLOR_CONTROL_COLOR_TEMP_PHYSICAL_MIN_MIREDS_ID, &cold) \
    ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_COLOR_CONTROL_COLOR_TEMP_PHYSICAL_MAX_MIREDS_ID, &warm) \
  ZB_ZCL_FINISH_DECLARE_ATTRIB_LIST; \
  }
