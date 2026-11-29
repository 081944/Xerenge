#pragma once

#include <cstdint>
#include <cstring>
#if defined(__aarch64__)
#include <arm_neon.h>
#endif

namespace rex::plume_renderer {

// One float register is four big-endian words. Check it in one vector on ARM
// instead of branching separately for each component, storing only on change.
inline bool CopyBeRegisterChanged(uint32_t* dst, const uint8_t* src) {
#if defined(__aarch64__)
  const uint32x4_t value = vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(src)));
  if (vmaxvq_u32(veorq_u32(value, vld1q_u32(dst))) == 0) return false;
  vst1q_u32(dst, value);
  return true;
#else
  bool changed = false;
  for (unsigned c = 0; c < 4; ++c) {
    const auto* p = src + c * 4;
    const uint32_t value = (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) |
                           (uint32_t(p[2]) << 8) | p[3];
    if (dst[c] != value) { dst[c] = value; changed = true; }
  }
  return changed;
#endif
}

}  // namespace rex::plume_renderer
