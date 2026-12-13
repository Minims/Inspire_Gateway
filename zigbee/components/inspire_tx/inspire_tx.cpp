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
constexpr unsigned slot_us = 2800;
mpsl_timeslot_request_t first_slot{}, next_slot{};
mpsl_timeslot_session_id_t session;
mpsl_timeslot_signal_return_param_t result{};
RadioPacketBuffer packet;
std::atomic<bool> idle{false};
unsigned sent;
bool wake;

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
    Radio::configureRadio();
    wake = true;
    NRF_RADIO->INTENCLR = 0xffffffff;
    NRF_RADIO->INTENSET = RADIO_INTENSET_DISABLED_Msk;
    NVIC_EnableIRQ(RADIO_IRQn);
    Radio::startHardwarePacket(Radio::configureWake());
    return &result;
  }
  if (signal == MPSL_TIMESLOT_SIGNAL_RADIO) {
    if (!NRF_RADIO->EVENTS_DISABLED) return &result;
    NRF_RADIO->EVENTS_DISABLED = 0;
    if (wake) {
      wake = false;
      Radio::configureRadio();
      Radio::startHardwarePacket(&packet);
      return &result;
    }
    ++sent;
  }
  NRF_TIMER0->INTENCLR = TIMER_INTENCLR_COMPARE0_Msk;
  NRF_TIMER0->EVENTS_COMPARE[0] = 0;
  NRF_RADIO->INTENCLR = 0xffffffff;
  NRF_RADIO->SHORTS = 0;
  if (signal == MPSL_TIMESLOT_SIGNAL_TIMER0) {
    NRF_RADIO->POWER = 0;
    NRF_RADIO->POWER = 1;
  }
  result.callback_action = MPSL_TIMESLOT_SIGNAL_ACTION_END;
  if (signal == MPSL_TIMESLOT_SIGNAL_RADIO && sent < repeats) {
    // 3406.25 us per frame, measured from the start of the preceding slot.
    next_slot.params.normal.distance_us = 3406 + (sent % 4 == 0);
    result.params.request.p_next = &next_slot;
    result.callback_action = MPSL_TIMESLOT_SIGNAL_ACTION_REQUEST;
  }
  return &result;
}
}  // namespace

void InspireTx::setup() {
  first_slot.request_type = MPSL_TIMESLOT_REQ_TYPE_EARLIEST;
  first_slot.params.earliest = {MPSL_TIMESLOT_HFCLK_CFG_XTAL_GUARANTEED,
                                MPSL_TIMESLOT_PRIORITY_HIGH, slot_us, 200000};
  next_slot.request_type = MPSL_TIMESLOT_REQ_TYPE_NORMAL;
  next_slot.params.normal = {MPSL_TIMESLOT_HFCLK_CFG_XTAL_GUARANTEED,
                             MPSL_TIMESLOT_PRIORITY_HIGH, 3406, slot_us};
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

bool InspireTx::enqueue(const uint8_t *frame) {
  if (this->is_failed() || !queue_.push(frame)) {
    ESP_LOGW(TAG, "RF command rejected");
    return false;
  }
  ESP_LOGI(TAG, "Queued RF command");
  return true;
}

bool InspireTx::power(Room room, bool on) { return enqueue(frame_for(room, on ? 0 : 1)); }
bool InspireTx::adjust(Room room, float code) { return code == 0 || enqueue(adjustment(room, code)); }

void InspireTx::loop() {
  const uint32_t now = millis();
  if (active_) {
    if (!idle.exchange(false)) return;
    if (sent != repeats)
      ESP_LOGW(TAG, "Burst interrupted after %u/%u frames", sent, repeats);
    else
      ESP_LOGI(TAG, "Sent %u frames", sent);
    active_ = false;
    cooling_down_ = true;
    next_command_ms_ = now + 150;
  }
  if (cooling_down_ && static_cast<int32_t>(now - next_command_ms_) < 0) return;
  cooling_down_ = false;
  auto frame = queue_.pop();
  if (!frame) return;
  memcpy(packet.bytes, frame, Radio::RADIO_FRAME_BYTES);
  sent = 0;
  idle.store(false);
  int err = MULTITHREADING_LOCK_ACQUIRE();
  if (!err) {
    err = mpsl_timeslot_request(session, &first_slot);
    MULTITHREADING_LOCK_RELEASE();
  }
  if (err)
    ESP_LOGW(TAG, "Radio request failed: %d", err);
  else {
    ESP_LOGI(TAG, "Requested radio slot");
    active_ = true;
  }
}
}  // namespace esphome::inspire_tx
