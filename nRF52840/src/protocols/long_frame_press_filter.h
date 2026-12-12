#pragma once
#include "long_frame_actions.h"

namespace LongFrame {
class PressFilter {
 public:
  bool forward(const uint8_t *payload, unsigned length, bool firstInBurst, uint32_t nowUs) {
    const uint8_t *token = length >= 12 ? payload + 4 : payload;
    const uint32_t prefix = length >= 12 ?
        ((uint32_t(payload[0]) << 24) | (uint32_t(payload[1]) << 16) | (uint32_t(payload[2]) << 8) | payload[3]) : 0;
    const int action = actionIndex(token);
    if (action < 0) return firstInBurst; // Preserve unknown raw RX diagnostics.
    // A single adjustment tap on the tested remote can have two groups
    // separated by 76-97 ms while scanning. There is no decoded press counter.
    const bool fresh = prefix != lastPrefix || action != lastAction || uint32_t(nowUs - lastValidUs) >= 150000;
    lastPrefix = prefix;
    lastAction = action;
    lastValidUs = nowUs;
    return fresh;
  }

  bool forward(const uint8_t token[8], bool firstInBurst, uint32_t nowUs) {
    return forward(token, 8, firstInBurst, nowUs);
  }

 private:
  uint32_t lastPrefix = 0;
  int lastAction = -1;
  uint32_t lastValidUs = 0;
};
} // namespace LongFrame
