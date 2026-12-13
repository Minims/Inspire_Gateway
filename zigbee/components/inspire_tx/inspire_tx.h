#pragma once
#include "esphome/core/component.h"
#include "commands.h"

namespace esphome::inspire_tx {


class InspireTx : public Component {
 public:
  void setup() override;
  void loop() override;
  bool power(Room room, bool on);
  bool adjust(Room room, float code);
 protected:
  bool enqueue(const uint8_t *frame);
  CommandQueue queue_;
  uint32_t next_command_ms_{0};
  bool active_{false};
  bool cooling_down_{false};
};
}  // namespace esphome::inspire_tx
