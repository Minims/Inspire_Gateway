#pragma once
#include "alex_remotes_frames.h"
#include "long_frame_actions.h"
#include <cmath>

namespace esphome::inspire_tx {
enum class Room { Cellier, Dressing };

inline const uint8_t *frame_for(Room room, unsigned action) {
  constexpr uint8_t cellier[] = {0xc0, 0xd7, 0x86, 0xd0};
  constexpr uint8_t dressing[] = {0x70, 0x14, 0x53, 0x59};
  constexpr uint8_t extra[][8] = {
      {0x49, 0xc4, 0x58, 0x65, 0x68, 0x0c, 0xf9, 0x73}, // Moon
      {0x62, 0x79, 0x81, 0x82, 0x52, 0xf6, 0x6a, 0xae}, // Cycle
      {0x51, 0x70, 0xfa, 0x01, 0x52, 0x17, 0x79, 0xcd}, // Centre
  };
  uint8_t token[8];
  if (action < 7) {
    memcpy(token, LongFrame::Fingerprints[action], sizeof(token));
    token[0] |= 0x40; // Captured Cellier and Dressing variant.
  } else if (action < 10) {
    memcpy(token, extra[action - 7], sizeof(token));
  } else {
    return nullptr;
  }
  return AlexRemotes::findFrame188(room == Room::Cellier ? cellier : dressing, token);
}

inline const uint8_t *adjustment(Room room, float code) {
  if (!(code >= 1 && code <= 8) || std::floor(code) != code)
    return nullptr;
  return frame_for(room, static_cast<unsigned>(code) + 1);
}

class CommandQueue {
 public:
  bool push(const uint8_t *frame) {
    if (!frame || count_ == capacity) return false;
    frames_[(head_ + count_) % capacity] = frame;
    ++count_;
    return true;
  }
  const uint8_t *pop() {
    if (!count_) return nullptr;
    auto frame = frames_[head_];
    head_ = (head_ + 1) % capacity;
    --count_;
    return frame;
  }
 private:
  static constexpr unsigned capacity = 16;
  const uint8_t *frames_[capacity]{};
  unsigned head_{0}, count_{0};
};
}
