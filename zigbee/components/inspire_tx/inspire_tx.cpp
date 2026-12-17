#include "inspire_tx.h"
#include "2ano4_25w2r4g.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include <atomic>
#include <mpsl.h>
#include <mpsl_timeslot.h>
#include <multithreading_lock.h>

namespace esphome::inspire_tx {
namespace {
using Radio = Fcc2ano425w2r4gProtocol;
constexpr char TAG[] = "inspire_tx";
constexpr unsigned repeats = 150;
constexpr unsigned slot_us = 2500;

constexpr unsigned frame_start_us(unsigned index) {
  // Leave two extra periods for Zigbee RX and its ACK between groups of 25.
  const unsigned periods = index + 2 * (index / 25);
  return periods * Radio::PACKET_INTERVAL_NS / 1000;
}
static_assert(frame_start_us(4) == 13625);
static_assert(frame_start_us(25) >= frame_start_us(24) + slot_us + 7500);

mpsl_timeslot_request_t first_slot{}, next_slot{};
mpsl_timeslot_session_id_t session;
mpsl_timeslot_signal_return_param_t result{};
RadioPacketBuffer packet;
const Profile *active_profile;
std::atomic<bool> idle{false};
unsigned sent;
bool sending_data;

mpsl_timeslot_signal_return_param_t *signal_handler(mpsl_timeslot_session_id_t, uint32_t signal) {
  if (signal == MPSL_TIMESLOT_SIGNAL_SESSION_IDLE || signal == MPSL_TIMESLOT_SIGNAL_BLOCKED ||
      signal == MPSL_TIMESLOT_SIGNAL_CANCELLED || signal == MPSL_TIMESLOT_SIGNAL_INVALID_RETURN) {
    idle.store(true);
    return nullptr;
  }
  if (signal != MPSL_TIMESLOT_SIGNAL_START && signal != MPSL_TIMESLOT_SIGNAL_RADIO &&
      signal != MPSL_TIMESLOT_SIGNAL_TIMER0)
    return nullptr;

  result.callback_action = MPSL_TIMESLOT_SIGNAL_ACTION_NONE;
  if (signal == MPSL_TIMESLOT_SIGNAL_START) {
    // MPSL starts TIMER0 at 1 MHz. Leave time to turn off RADIO on a stalled transfer.
    NRF_TIMER0->CC[0] = slot_us - 250;
    NRF_TIMER0->EVENTS_COMPARE[0] = 0;
    NRF_TIMER0->INTENSET = TIMER_INTENSET_COMPARE0_Msk;
    Radio::configureRadioFor(active_profile->address, active_profile->channel);
    sending_data = false;
    NRF_RADIO->INTENCLR = 0xffffffff;
    NRF_RADIO->EVENTS_DISABLED = 0;
    NVIC_ClearPendingIRQ(RADIO_IRQn);
    NRF_RADIO->INTENSET = RADIO_INTENSET_DISABLED_Msk;
    NVIC_EnableIRQ(RADIO_IRQn);
    Radio::startHardwarePacket(Radio::configureWake());
    return &result;
  }
  if (signal == MPSL_TIMESLOT_SIGNAL_RADIO) {
    if (!NRF_RADIO->EVENTS_DISABLED) return &result;
    NRF_RADIO->EVENTS_DISABLED = 0;
    if (!NRF_RADIO->EVENTS_END) return &result;
    if (!sending_data) {
      sending_data = true;
      Radio::configureRadioFor(active_profile->address, active_profile->channel);
      Radio::startHardwarePacket(&packet);
      return &result;
    }
    ++sent;
  }
  NRF_TIMER0->INTENCLR = TIMER_INTENCLR_COMPARE0_Msk;
  NRF_TIMER0->EVENTS_COMPARE[0] = 0;
  NRF_RADIO->INTENCLR = 0xffffffff;
  NVIC_DisableIRQ(RADIO_IRQn);
  NRF_RADIO->SHORTS = 0;
  if (signal == MPSL_TIMESLOT_SIGNAL_TIMER0) {
    NRF_RADIO->POWER = 0;
    NRF_RADIO->POWER = 1;
  }
  NVIC_ClearPendingIRQ(RADIO_IRQn);
  result.callback_action = MPSL_TIMESLOT_SIGNAL_ACTION_END;
  if (signal == MPSL_TIMESLOT_SIGNAL_RADIO && sent < repeats) {
    next_slot.params.normal.distance_us = frame_start_us(sent) - frame_start_us(sent - 1);
    result.params.request.p_next = &next_slot;
    result.callback_action = MPSL_TIMESLOT_SIGNAL_ACTION_REQUEST;
  }
  return &result;
}
}  // namespace

void InspireTx::setup() {
  for (const auto &lamp : lamps_) {
    for (unsigned action = 0; action < 10; ++action) {
      if (frame_for(lamp.profile, action)) continue;
      ESP_LOGE(TAG, "Missing action %u for remote %02X%02X%02X%02X", action, lamp.profile.remote[0],
               lamp.profile.remote[1], lamp.profile.remote[2], lamp.profile.remote[3]);
      this->mark_failed();
      return;
    }
  }
  first_slot.request_type = MPSL_TIMESLOT_REQ_TYPE_EARLIEST;
  first_slot.params.earliest = {MPSL_TIMESLOT_HFCLK_CFG_XTAL_GUARANTEED,
                                MPSL_TIMESLOT_PRIORITY_NORMAL, slot_us, 200000};
  next_slot.request_type = MPSL_TIMESLOT_REQ_TYPE_NORMAL;
  next_slot.params.normal = {MPSL_TIMESLOT_HFCLK_CFG_XTAL_GUARANTEED,
                             MPSL_TIMESLOT_PRIORITY_NORMAL, frame_start_us(1), slot_us};
  int err = MULTITHREADING_LOCK_ACQUIRE();
  if (!err) {
    err = mpsl_timeslot_session_open(signal_handler, &session);
    MULTITHREADING_LOCK_RELEASE();
  }
  if (err) {
    ESP_LOGE(TAG, "Cannot open radio session: %d", err);
    this->mark_failed();
  }
}

bool InspireTx::enqueue(Command command) {
  if (this->is_failed() || !queue_.push(command)) {
    ESP_LOGW(TAG, "RF command rejected");
    return false;
  }
  ESP_LOGI(TAG, "Queued RF command");
  return true;
}

void InspireTx::bind_light(zb_af_endpoint_desc_t &descriptor, Profile profile) {
  const uint8_t endpoint = descriptor.ep_id;
  lamps_[endpoint - 1].profile = profile;
  // ESPHome's generic endpoint leaves these empty, but ZBOSS needs a slot even at transition=0.
  descriptor.cvc_alarm_count = 1;
  descriptor.cvc_alarm_info = &transitions_[endpoint - 1];
  // ZBOSS skips unchanged values. A physical remote may have changed the lamp.
  static InspireTx *gateway = this;
  descriptor.device_handler = [](zb_bufid_t buf) -> zb_uint8_t {
    auto *hdr = ZB_BUF_GET_PARAM(buf, zb_zcl_parsed_hdr_t);
    if (hdr->is_common_command || hdr->is_manuf_specific || hdr->cmd_direction != ZB_ZCL_FRAME_DIRECTION_TO_SRV)
      return ZB_FALSE;
    uint8_t ep = ZB_ZCL_PARSED_HDR_SHORT_DATA(hdr).dst_endpoint;
    Room room = ep == 1 ? Room::First : Room::Second;
    if (hdr->cluster_id == ZB_ZCL_CLUSTER_ID_ON_OFF && hdr->cmd_id <= ZB_ZCL_CMD_ON_OFF_ON_ID) {
      auto *state = zb_zcl_get_attr_desc_a(ep, hdr->cluster_id, ZB_ZCL_CLUSTER_SERVER_ROLE,
                                           ZB_ZCL_ATTR_ON_OFF_ON_OFF_ID);
      bool on = hdr->cmd_id == ZB_ZCL_CMD_ON_OFF_ON_ID;
      if (state && ZB_ZCL_GET_ATTRIBUTE_VAL_8(state) == on)
        gateway->defer([room, on]() { gateway->power(room, on); });
    } else if (hdr->cluster_id == ZB_ZCL_CLUSTER_ID_COLOR_CONTROL &&
               hdr->cmd_id == ZB_ZCL_CMD_COLOR_CONTROL_MOVE_TO_COLOR_TEMPERATURE && zb_buf_len(buf) >= 4) {
      auto *data = static_cast<const uint8_t *>(zb_buf_begin(buf));
      uint16_t value = data[0] | (data[1] << 8);
      auto *temp = zb_zcl_get_attr_desc_a(ep, hdr->cluster_id, ZB_ZCL_CLUSTER_SERVER_ROLE,
                                          ZB_ZCL_ATTR_COLOR_CONTROL_COLOR_TEMPERATURE_ID);
      if (temp && ZB_ZCL_GET_ATTRIBUTE_VAL_16(temp) == value)
        gateway->defer([room, value]() {
          gateway->lamps_[unsigned(room)].temperature.set(value, cold_mireds, warm_mireds);
        });
    }
    return ZB_FALSE;
  };
}

void InspireTx::on_zcl_device_event(zb_bufid_t buf) {
  auto *cb = ZB_BUF_GET_PARAM(buf, zb_zcl_device_callback_param_t);
  const uint8_t endpoint = cb->endpoint;
  Room room = endpoint == 1 ? Room::First : Room::Second;
  auto &attr = cb->cb_param.set_attr_value_param;
  if (cb->device_cb_id == ZB_ZCL_LEVEL_CONTROL_SET_VALUE_CB_ID ||
      (cb->device_cb_id == ZB_ZCL_SET_ATTR_VALUE_CB_ID &&
       attr.cluster_id == ZB_ZCL_CLUSTER_ID_LEVEL_CONTROL &&
       attr.attr_id == ZB_ZCL_ATTR_LEVEL_CONTROL_CURRENT_LEVEL_ID)) {
    unsigned level = cb->device_cb_id == ZB_ZCL_LEVEL_CONTROL_SET_VALUE_CB_ID
                         ? cb->cb_param.level_control_set_value_param.new_value : attr.values.data8;
    // MoveToLevelWithOnOff updates OnOff directly, without a separate power callback.
    auto *state = zb_zcl_get_attr_desc_a(endpoint, ZB_ZCL_CLUSTER_ID_ON_OFF,
                                        ZB_ZCL_CLUSTER_SERVER_ROLE, ZB_ZCL_ATTR_ON_OFF_ON_OFF_ID);
    bool on = level && state && ZB_ZCL_GET_ATTRIBUTE_VAL_8(state);
    this->defer([this, room, level, on]() {
      auto &lamp = lamps_[unsigned(room)];
      if (lamp.on != on) power(room, on);
      if (level) lamp.brightness.set(level, 1, 254);
    });
  } else if (cb->device_cb_id == ZB_ZCL_SET_ATTR_VALUE_CB_ID &&
             attr.cluster_id == ZB_ZCL_CLUSTER_ID_ON_OFF && attr.attr_id == ZB_ZCL_ATTR_ON_OFF_ON_OFF_ID) {
    bool on = attr.values.data8;
    this->defer([this, room, on]() { power(room, on); });
  } else if (cb->device_cb_id == ZB_ZCL_SET_ATTR_VALUE_CB_ID &&
             attr.cluster_id == ZB_ZCL_CLUSTER_ID_COLOR_CONTROL &&
             attr.attr_id == ZB_ZCL_ATTR_COLOR_CONTROL_COLOR_TEMPERATURE_ID) {
    uint16_t value = attr.values.data16;
    this->defer([this, room, value]() {
      lamps_[unsigned(room)].temperature.set(value, cold_mireds, warm_mireds);
    });
  } else {
    cb->status = RET_NOT_IMPLEMENTED;
  }
}

void InspireTx::power(Room room, bool on) {
  auto &lamp = lamps_[unsigned(room)];
  if (!enqueue({&lamp.profile, frame_for(lamp.profile, on ? 0 : 1)})) return;
  lamp.on = on;
  if (!on) lamp.cancel();
}

bool InspireTx::adjust(Room room, float code) {
  if (code == 0) return true;
  auto &lamp = lamps_[unsigned(room)];
  if (!enqueue({&lamp.profile, adjustment(lamp.profile, code)})) return false;
  lamp.cancel();
  return true;
}

Command InspireTx::next_frame() {
  if (auto command = queue_.pop(); command.frame) return command;
  for (unsigned i = 0; i < 2; ++i) {
    unsigned index = next_lamp_;
    next_lamp_ ^= 1;
    auto &lamp = lamps_[index];
    if (!lamp.on) continue;
    for (Axis *axis : {&lamp.brightness, &lamp.temperature}) {
      int direction = axis->direction();
      if (!direction) continue;
      unsigned action = axis == &lamp.brightness ? 2 : 4;
      moving_ = axis;
      axis->pending = direction;
      return {&lamp.profile, frame_for(lamp.profile, action + (direction < 0))};
    }
  }
  return {};
}

void InspireTx::loop() {
  const uint32_t now = millis();
  if (active_) {
    if (!idle.exchange(false)) return;
    active_ = false;
    cooling_down_ = true;
    // A timeout after TX started can hide a completed press. Never replay it.
    if (!sent && !sending_data && retries_ < 2 && (!moving_ || moving_->pending)) {
      ++retries_;
      next_command_ms_ = now + 30;
      return;
    }
    retries_ = 0;
    if (sent != repeats)
      ESP_LOGW(TAG, "Burst interrupted after %u/%u frames", sent, repeats);
    else
      ESP_LOGI(TAG, "Sent %u frames", sent);
    if (moving_) moving_->finish(sent == repeats);
    moving_ = nullptr;
    next_command_ms_ = now + 150;
  }
  if (cooling_down_ && static_cast<int32_t>(now - next_command_ms_) < 0) return;
  cooling_down_ = false;
  if (moving_ && !moving_->pending) {
    moving_ = nullptr;
    retries_ = 0;
  }
  if (!retries_) {
    auto command = next_frame();
    if (!command.frame) return;
    active_profile = command.profile;
    memcpy(packet.bytes, command.frame, Radio::RADIO_FRAME_BYTES);
  }
  sent = 0;
  sending_data = false;
  idle.store(false);
  int err = MULTITHREADING_LOCK_ACQUIRE();
  if (!err) {
    err = mpsl_timeslot_request(session, &first_slot);
    MULTITHREADING_LOCK_RELEASE();
  }
  if (err) {
    ESP_LOGW(TAG, "Radio request failed: %d", err);
    idle.store(true);
  } else {
    ESP_LOGI(TAG, "Requested radio slot");
  }
  active_ = true;
}
}  // namespace esphome::inspire_tx
