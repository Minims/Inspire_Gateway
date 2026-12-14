#include <initializer_list>
#include "commands.h"
#include <cassert>
#include <limits>

using namespace esphome::inspire_tx;

static int run(Axis &axis) {
  int delta = 0;
  for (int presses = 0; axis.direction(); ++presses) {
    assert(presses < 2 * Axis::steps);
    axis.pending = axis.direction();
    delta += axis.pending;
    axis.finish(true);
  }
  return delta;
}

int main() {
  Lamp cellier, dressing;
  auto &level = cellier.brightness;
  auto &white = cellier.temperature;
  assert(!level.direction() && !white.direction());
  level.set(255, 1, 254);
  white.set(0xffff, cold_mireds, warm_mireds);
  assert(!level.direction() && !white.direction());
  level.set(254, 1, 254);
  white.set(cold_mireds, cold_mireds, warm_mireds);
  assert(run(level) == 10 && run(white) == -10);
  white.set(warm_mireds, cold_mireds, warm_mireds);
  assert(run(white) == 10);
  level.set(128, 1, 254);
  assert(run(level) == -5);
  level.set(127, 1, 254);
  assert(!level.direction());
  level.set(1, 1, 254);
  level.pending = level.direction();
  level.set(254, 1, 254);
  level.finish(true);
  assert(run(level) == 6);
  level.set(1, 1, 254);
  level.pending = level.direction();
  level.finish(false);
  assert(!level.direction() && level.position == -1);
  level.set(1, 1, 254);
  level.pending = level.direction();
  dressing.brightness.set(254, 1, 254);
  cellier.cancel();
  level.finish(true);
  assert(!level.direction() && !white.direction());
  assert(run(dressing.brightness) == 10);

  CommandQueue queue;
  const Profile first{{0xc0, 0xd7, 0x86, 0xd0}, {0x4e, 0x22, 0xc3, 0x2b, 0x40}, 7};
  const Profile second{{0x70, 0x14, 0x53, 0x59}, {1, 2, 3, 4, 5}, 11};
  assert(!queue.pop().frame);
  assert(!frame_for(Profile{}, 0));
  for (auto profile : {&first, &second}) {
    const uint8_t brighter[] = {0x40, 0xe0, 0x28, 0xa6, 0xb3, 0x65, 0x0a, 0xfc};
    const uint8_t dimmer[] = {0x66, 0x0c, 0x7f, 0x15, 0x4a, 0xb2, 0x29, 0x29};
    assert(adjustment(*profile, 1) == AlexRemotes::findFrame188(profile->remote, brighter));
    assert(adjustment(*profile, 2) == AlexRemotes::findFrame188(profile->remote, dimmer));
    for (unsigned action = 0; action < 10; ++action) {
      auto frame = frame_for(*profile, action);
      assert(frame && !memcmp(frame + 100, profile->remote, 4));
      for (unsigned earlier = 0; earlier < action; ++earlier)
        assert(frame != frame_for(*profile, earlier));
      if (action >= 2) assert(adjustment(*profile, action - 1) == frame);
    }
    for (float invalid : {0.f, 1.5f, 9.f, std::numeric_limits<float>::quiet_NaN()})
      assert(!queue.push({profile, adjustment(*profile, invalid)}));
  }
  auto centre = adjustment(first, 8);
  const uint8_t token[] = {0x51, 0x70, 0xfa, 0x01, 0x52, 0x17, 0x79, 0xcd};
  for (unsigned i = 0; i < sizeof(token); ++i)
    assert(uint8_t((centre[107 + i] << 1) | (centre[108 + i] >> 7)) == token[i]);
  assert(memcmp(centre + 156, adjustment(second, 8) + 156, 32) != 0);
  Command up{&first, adjustment(first, 1)};
  Command off{&second, frame_for(second, 1)};
  for (int run = 0; run < 3; ++run) {
    for (int i = 0; i < 16; ++i) assert(queue.push(i < 15 ? up : off));
    assert(!queue.push(off));
    for (int i = 0; i < 16; ++i) {
      auto next = queue.pop();
      auto expected = i < 15 ? up : off;
      assert(next.profile == expected.profile && next.frame == expected.frame);
    }
    assert(!queue.pop().frame);
  }
}
