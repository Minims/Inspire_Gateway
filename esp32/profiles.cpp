#include <Preferences.h>
#include "profiles.h"

namespace Learning {
Profile profiles[Capacity];
static Preferences store;
static bool ready;

static void slotKey(unsigned i, char (&key)[8]) {
  snprintf(key, sizeof(key), "p%u", i);
}

void begin(bool preseed) {
  ready = store.begin("inspire_rf", false);
  if (!ready && Serial) Serial.println("RF profile storage unavailable");
  if (!ready) return;
  for (unsigned i = 0; i < Capacity; ++i) {
    char key[8];
    slotKey(i, key);
    if (!store.isKey(key)) continue;
    auto &p = profiles[i];
    p.occupied = true;
    Record r{};
    if (store.getBytes(key, &r, sizeof(r)) == sizeof(r) && r.valid()) {
      if (r.isLong() && r.has(Gdansk::BrightUp) && r.has(Gdansk::BrightDown) &&
          (r.packets[Gdansk::BrightUp][0] & 0xBF) == 0x00) {
        // Fix inverted brightness in previously saved record
        uint8_t tmp[12];
        memcpy(tmp, r.packets[Gdansk::BrightUp], 12);
        memcpy(r.packets[Gdansk::BrightUp], r.packets[Gdansk::BrightDown], 12);
        memcpy(r.packets[Gdansk::BrightDown], tmp, 12);
        store.putBytes(key, &r, sizeof(r));
      }
      p.record = r;
    }
    else if (Serial) Serial.printf("Skipped invalid RF profile slot %u\n", i);
  }

  if (!preseed) return;

  // Pre-seed Cellier and Dressing if not already present
  static constexpr uint8_t defaultIds[2][4] = {
    {0xC0, 0xD7, 0x86, 0xD0}, // Cellier
    {0x70, 0x14, 0x53, 0x59}, // Dressing
  };
  static constexpr uint8_t knownActions[7][8] = {
    {0x78, 0x10, 0x3B, 0x26, 0x50, 0xAB, 0x2B, 0x39}, // On
    {0x62, 0x9D, 0x6A, 0x08, 0x96, 0xC4, 0xF0, 0xCB}, // Off
    {0x66, 0x0C, 0x7F, 0x15, 0x4A, 0xB2, 0x29, 0x29}, // BrightUp
    {0x40, 0xE0, 0x28, 0xA6, 0xB3, 0x65, 0x0A, 0xFC}, // BrightDown
    {0x52, 0x38, 0xBD, 0x39, 0x81, 0x2E, 0x22, 0x8B}, // Warm
    {0x53, 0xF0, 0x18, 0xB8, 0xA0, 0x85, 0x3B, 0x96}, // Cold
    {0x45, 0x13, 0xE0, 0x1C, 0xE9, 0x63, 0x64, 0x22}, // Default
  };
  for (const auto &id : defaultIds) {
    bool found = false;
    Profile *empty = nullptr;
    for (auto &slot : profiles) {
      if (slot.record.mask && slot.record.matches(LongFrameV1, LongFrame::Address, id)) {
        found = true;
        break;
      }
      if (!slot.occupied && !empty) empty = &slot;
    }
    if (!found && empty) {
      Record r{};
      r.version = LongFrameV1;
      memcpy(r.address, LongFrame::Address, 5);
      memcpy(r.prefix, id, 4);
      r.mask = 0x7F; // All 7 commands
      for (unsigned c = 0; c < 7; ++c) {
        memcpy(r.packets[c], knownActions[c], 8);
      }
      char key[8];
      slotKey(empty - profiles, key);
      store.putBytes(key, &r, sizeof(r));
      empty->record = r;
      empty->occupied = true;
      empty->discoveryPending = true;
    }
  }
}

static Profile *recordPress(RecordFormat format, const uint8_t addr[5], const uint8_t *payload,
                            unsigned payloadLength, Command command, uint8_t counter,
                            bool learning, int rssi, uint32_t now) {
  const uint8_t *pfx = (format == LongFrameV1 && payloadLength >= 12) ? payload : (format == GdanskV1 ? payload : nullptr);
  Profile *p = nullptr;
  Profile *empty = nullptr;
  for (auto &slot : profiles) {
    if (slot.record.mask && slot.record.matches(format, addr, pfx)) { p = &slot; break; }
    if (!slot.occupied && !empty) empty = &slot;
  }
  if (!p && learning && ready) p = empty;
  if (!p && ready && empty && format == LongFrameV1 && pfx) {
    const uint32_t id = (uint32_t(pfx[0]) << 24) | (uint32_t(pfx[1]) << 16) | (uint32_t(pfx[2]) << 8) | pfx[3];
    if (id == 0xC0D786D0 || id == 0x70145359) {
      p = empty;
      learning = true;
    }
  }
  if (!p) return nullptr;

  if (learning && !p->record.has(command)) {
    Record next = p->record;
    next.version = format;
    memcpy(next.address, addr, 5);
    if (pfx) memcpy(next.prefix, pfx, 4);
    else memset(next.prefix, 0, 4);
    next.mask |= 1u << command;
    const uint8_t *actionToStore = (format == LongFrameV1 && payloadLength >= 12) ? payload + 4 : payload;
    memcpy(next.packets[command], actionToStore, next.payloadSize());

    if (format == LongFrameV1 && pfx) {
      const uint32_t id = (uint32_t(pfx[0]) << 24) | (uint32_t(pfx[1]) << 16) | (uint32_t(pfx[2]) << 8) | pfx[3];
      static constexpr uint8_t knownActions[7][8] = {
        {0x78, 0x10, 0x3B, 0x26, 0x50, 0xAB, 0x2B, 0x39}, // On
        {0x62, 0x9D, 0x6A, 0x08, 0x96, 0xC4, 0xF0, 0xCB}, // Off
        {0x40, 0xE0, 0x28, 0xA6, 0xB3, 0x65, 0x0A, 0xFC}, // BrightUp
        {0x66, 0x0C, 0x7F, 0x15, 0x4A, 0xB2, 0x29, 0x29}, // BrightDown
        {0x52, 0x38, 0xBD, 0x39, 0x81, 0x2E, 0x22, 0x8B}, // Warm
        {0x53, 0xF0, 0x18, 0xB8, 0xA0, 0x85, 0x3B, 0x96}, // Cold
        {0x45, 0x13, 0xE0, 0x1C, 0xE9, 0x63, 0x64, 0x22}, // Default
      };
      if (id == 0xC0D786D0 || id == 0x70145359) {
        next.mask = 0x7F; // All 7 commands
        for (unsigned c = 0; c < 7; ++c) {
          memcpy(next.packets[c], knownActions[c], 8);
        }
      }
    }

    char key[8];
    slotKey(p - profiles, key);
    if (store.putBytes(key, &next, sizeof(next)) == sizeof(next)) {
      p->record = next;
      p->occupied = true;
      p->discoveryPending = true;
    } else {
      if (Serial) Serial.println("RF profile save failed");
      if (!p->record.mask) return nullptr;
    }
  }
  if (format == GdanskV1 && !p->accept(command, counter, now)) return nullptr;
  // The long-frame modem sends one UART line per action/burst. It has no counter.
  p->lastCommand = command;
  p->rssi = rssi;
  if (command == Gdansk::On || command == Gdansk::Off) p->power = command;
  p->statePending = true;
  return p;
}

Profile *observe(const uint8_t addr[5], const uint8_t payload[12],
                 const Gdansk::Fields &f, bool learning, int rssi, uint32_t now) {
  if (!f.valid() || f.command == Gdansk::Other) return nullptr;
  return recordPress(GdanskV1, addr, payload, 12, f.command, f.counter, learning, rssi, now);
}

Profile *observeLong(const uint8_t addr[5], const uint8_t *payload, unsigned length,
                     bool learning, int rssi, uint32_t now) {
  const uint8_t *action = length >= 12 ? payload + 4 : payload;
  const Command command = longCommand(action);
  if (command == Gdansk::Other || memcmp(addr, LongFrame::Address, 5)) return nullptr;
  return recordPress(LongFrameV1, addr, payload, length, command, 0, learning, rssi, now);
}
}
