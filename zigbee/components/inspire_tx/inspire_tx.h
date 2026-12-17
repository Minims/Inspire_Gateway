#pragma once
#include "esphome/core/component.h"
#include "light_attributes.h"

namespace esphome::inspire_tx {

class InspireTx : public Component {
 public:
  void setup() override;
  void loop() override;
  void bind_light(zb_af_endpoint_desc_t &descriptor, Profile profile);
  void on_zcl_device_event(zb_bufid_t buf);
  bool adjust(Room room, float code);
 protected:
  void power(Room room, bool on);
  bool enqueue(Command command);
  Command next_frame();
  Lamp lamps_[2];
  zb_zcl_cvc_alarm_variables_t transitions_[2]{};
  Axis *moving_{nullptr};
  unsigned retries_{0};
  unsigned next_lamp_{0};
  CommandQueue queue_;
  uint32_t next_command_ms_{0};
  bool active_{false};
  bool cooling_down_{false};
};
}  // namespace esphome::inspire_tx
