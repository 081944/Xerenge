#pragma once
#include <cstdint>

namespace rex::input {
// Transform a copy of the physical state at read time. Held inputs and their
// releases therefore follow a new mapping immediately, without stuck buttons.
template <typename Gamepad>
void RemapAndroidGamepad(Gamepad& pad, uint32_t flags) {
  uint16_t buttons = pad.buttons;
  if (flags & 1) {
    const uint16_t faces = buttons & 0xF000;
    buttons = (buttons & ~0xF000) | ((faces & 0x5000) << 1) | ((faces & 0xA000) >> 1);
  }
  if (flags & 2) {
    const bool shoulder = (buttons & 0x0100) != 0;
    buttons = (buttons & ~0x0100) | (pad.left_trigger >= 30 ? 0x0100 : 0);
    pad.left_trigger = shoulder ? 255 : 0;
  }
  if (flags & 4) {
    const bool shoulder = (buttons & 0x0200) != 0;
    buttons = (buttons & ~0x0200) | (pad.right_trigger >= 30 ? 0x0200 : 0);
    pad.right_trigger = shoulder ? 255 : 0;
  }
  pad.buttons = buttons;
}
}  // namespace rex::input
