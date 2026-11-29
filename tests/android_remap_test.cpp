#include "android_remap.h"
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <initializer_list>

struct Pad {
  uint16_t buttons;
  uint8_t left_trigger, right_trigger;
  int16_t thumb_lx, thumb_ly, thumb_rx, thumb_ry;
};

int main() {
  using rex::input::RemapAndroidGamepad;
  // Every possible digital combination: face mapping is a permutation and
  // leaves the d-pad, Start, Back, sticks and shoulders untouched.
  for (uint32_t bits = 0; bits < 65536; ++bits) {
    Pad pad{uint16_t(bits), 63, 127, -123, 456, 789, -321};
    RemapAndroidGamepad(pad, 0);
    assert(pad.buttons == bits && pad.left_trigger == 63 && pad.right_trigger == 127);
    RemapAndroidGamepad(pad, 1);
    assert((pad.buttons & 0x0FFF) == (bits & 0x0FFF));
    assert(bool(pad.buttons & 0x1000) == bool(bits & 0x2000));
    assert(bool(pad.buttons & 0x2000) == bool(bits & 0x1000));
    assert(bool(pad.buttons & 0x4000) == bool(bits & 0x8000));
    assert(bool(pad.buttons & 0x8000) == bool(bits & 0x4000));
    RemapAndroidGamepad(pad, 1);
    assert(pad.buttons == bits);
    assert(pad.thumb_lx == -123 && pad.thumb_ly == 456 && pad.thumb_rx == 789 && pad.thumb_ry == -321);
  }
  // Independent shoulder options, analogue threshold, simultaneous presses
  // and releases, with all face/shoulder option combinations.
  for (uint32_t flags = 0; flags < 8; ++flags) {
    for (uint32_t buttons : {0u, 0x0100u, 0x0200u, 0x0300u, 0xA310u}) {
      for (uint8_t trigger : {0, 29, 30, 128, 255}) {
        Pad pad{uint16_t(buttons), trigger, uint8_t(255 - trigger)};
        RemapAndroidGamepad(pad, flags);
        assert(pad.left_trigger == ((flags & 2) ? ((buttons & 0x100) ? 255 : 0) : trigger));
        assert(pad.right_trigger == ((flags & 4) ? ((buttons & 0x200) ? 255 : 0) : 255 - trigger));
        assert(bool(pad.buttons & 0x100) == ((flags & 2) ? trigger >= 30 : bool(buttons & 0x100)));
        assert(bool(pad.buttons & 0x200) == ((flags & 4) ? 255 - trigger >= 30 : bool(buttons & 0x200)));
        assert((pad.buttons & 0xCF) == (buttons & 0xCF));
      }
    }
  }
  // A held physical A follows a live toggle, then returns on disable.
  const Pad held{0x1000, 0, 0};
  for (uint32_t flag : {0, 1, 0}) {
    Pad sample = held;
    RemapAndroidGamepad(sample, flag);
    assert(sample.buttons == (flag ? 0x2000 : 0x1000));
  }
  std::puts("Android remapping: all digital states, option combinations and trigger boundaries passed");
}
