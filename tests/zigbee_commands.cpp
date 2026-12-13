#include <initializer_list>
#include "commands.h"
#include <cassert>
#include <limits>

using namespace esphome::inspire_tx;

int main() {
  CommandQueue queue;
  assert(queue.pop() == nullptr);
  for (Room room : {Room::Cellier, Room::Dressing}) {
    unsigned extras = room == Room::Cellier ? 7 : 8;
    for (unsigned action = 0; action < extras + 2; ++action) {
      auto frame = frame_for(room, action);
      assert(frame && frame[100] == (room == Room::Cellier ? 0xc0 : 0x70));
      for (unsigned earlier = 0; earlier < action; ++earlier)
        assert(frame != frame_for(room, earlier));
      if (action >= 2) assert(adjustment(room, action - 1) == frame);
    }
    for (float invalid : {0.f, 1.5f, float(extras + 1), std::numeric_limits<float>::quiet_NaN()})
      assert(!queue.push(adjustment(room, invalid)));
  }
  auto up = adjustment(Room::Cellier, 1);
  auto off = frame_for(Room::Dressing, 1);
  for (int run = 0; run < 3; ++run) {
    for (int i = 0; i < 16; ++i) assert(queue.push(i < 15 ? up : off));
    assert(!queue.push(off));
    for (int i = 0; i < 16; ++i) assert(queue.pop() == (i < 15 ? up : off));
    assert(!queue.pop());
  }
}
