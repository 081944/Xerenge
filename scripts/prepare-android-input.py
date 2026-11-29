"""Build-local SDL input variant; leave the separate SDK checkout unchanged."""
from pathlib import Path
import sys


def prepare(source: str) -> str:
    replacements = [
        ('#include <rex/input/flags.h>', '#include <rex/input/flags.h>\n#include "android_remap.h"'),
        ('  std::memcpy(out_state, &controller->state, sizeof(*out_state));',
         '''  std::memcpy(out_state, &controller->state, sizeof(*out_state));
  const uint32_t remapping = uint32_t(SDL_GetNumberProperty(
      SDL_GetGlobalProperties(), "xerenge.input.remapping", 0));
  RemapAndroidGamepad(out_state->gamepad, remapping);
  // A live mapping change advances the packet even with a held input. Use a
  // revision, rather than flags, so disabling an option advances it as well.
  out_state->packet_number += uint32_t(SDL_GetNumberProperty(
      SDL_GetGlobalProperties(), "xerenge.input.revision", 0)) << 16;'''),
        ('''  const uint64_t curr_butts =
      is_active ? (static_cast<uint64_t>(static_cast<uint16_t>(controller->state.gamepad.buttons)) |
                   AnalogToKeyfield(controller->state.gamepad))''',
         '''  auto gamepad = controller->state.gamepad;
  RemapAndroidGamepad(gamepad, uint32_t(SDL_GetNumberProperty(
      SDL_GetGlobalProperties(), "xerenge.input.remapping", 0)));
  const uint64_t curr_butts =
      is_active ? (static_cast<uint64_t>(static_cast<uint16_t>(gamepad.buttons)) |
                   AnalogToKeyfield(gamepad))'''),
    ]
    for old, new in replacements:
        if source.count(old) != 1:
            raise ValueError(f"SDK SDL input contract changed: {old[:75]!r}")
        source = source.replace(old, new)
    return source


if __name__ == "__main__":
    source, output = map(Path, sys.argv[1:])
    content = prepare(source.read_text(encoding="utf-8"))
    output.parent.mkdir(parents=True, exist_ok=True)
    if not output.exists() or output.read_text(encoding="utf-8") != content:
        output.write_text(content, encoding="utf-8")
