#pragma once
#include "alex_remotes_frames.h"
#include "long_frame_actions.h"
#include <cmath>

namespace esphome::inspire_tx {
enum class Room { First, Second };
struct Profile {
  uint8_t remote[4], address[5], channel;
};
struct Command {
  const Profile *profile;
  const uint8_t *frame;
};
constexpr int cold_mireds = 153, warm_mireds = 370;

// The remotes only have +/- keys. Seek a stop once, then track completed presses.
struct Axis {
  static constexpr int steps = 10;
  int position = -1, target = -1, seek = 0, pending = 0;

  void set(int value, int low, int high) {
    if (value < low || value > high) return;
    target = ((value - low) * steps + (high - low) / 2) / (high - low);
    if (position < 0 && !seek) seek = target < steps / 2 ? -steps : steps;
  }
  int direction() const {
    if (target < 0) return 0;
    int delta = seek ? seek : target - position;
    return (delta > 0) - (delta < 0);
  }
  void finish(bool success) {
    if (!pending) return;
    if (!success) {
      *this = {};
      return;
    }
    if (seek) {
      seek -= pending;
      if (!seek) position = pending > 0 ? steps : 0;
    } else if (position >= 0) {
      position += pending;
    }
    pending = 0;
  }
};

struct Lamp {
  Profile profile{};
  bool on = false;
  Axis brightness, temperature;
  void cancel() {
    brightness = {};
    temperature = {};
  }
};

inline const uint8_t *frame_for(const Profile &profile, unsigned action) {
  constexpr uint8_t extra[][8] = {
      {0x49, 0xc4, 0x58, 0x65, 0x68, 0x0c, 0xf9, 0x73}, // Moon
      {0x62, 0x79, 0x81, 0x82, 0x52, 0xf6, 0x6a, 0xae}, // Cycle
      {0x51, 0x70, 0xfa, 0x01, 0x52, 0x17, 0x79, 0xcd}, // Centre
  };
  uint8_t token[8];
  if (action < 7) {
    // Both captured remotes reverse the generic brighter and dimmer codes.
    constexpr unsigned key[] = {0, 1, 3, 2, 4, 5, 6};
    memcpy(token, LongFrame::Fingerprints[key[action]], sizeof(token));
    token[0] |= 0x40; // Captured Cellier and Dressing variant.
  } else if (action < 10) {
    memcpy(token, extra[action - 7], sizeof(token));
  } else {
    return nullptr;
  }
  return AlexRemotes::findFrame188(profile.remote, token);
}

inline const uint8_t *adjustment(const Profile &profile, float code) {
  if (!(code >= 1 && code <= 8) || std::floor(code) != code)
    return nullptr;
  return frame_for(profile, static_cast<unsigned>(code) + 1);
}

class CommandQueue {
 public:
  bool push(Command command) {
    if (!command.profile || !command.frame || count_ == capacity) return false;
    frames_[(head_ + count_) % capacity] = command;
    ++count_;
    return true;
  }
  Command pop() {
    if (!count_) return {};
    auto frame = frames_[head_];
    head_ = (head_ + 1) % capacity;
    --count_;
    return frame;
  }
 private:
  static constexpr unsigned capacity = 16;
  Command frames_[capacity]{};
  unsigned head_{0}, count_{0};
};
}
