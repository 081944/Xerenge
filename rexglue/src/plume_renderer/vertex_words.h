#pragma once

#include <cmath>
#include <cstdint>
#if defined(__aarch64__)
#include <arm_neon.h>
#endif

namespace rex::plume_renderer {

// The four Xenos endian modes, applied after the bounded guest-memory reads.
// Unused components are zero and remain zero under all permutations.
inline void SwapVertexWords(uint32_t* data, uint32_t endian) {
#if defined(__aarch64__)
  const uint8x16_t bytes = vreinterpretq_u8_u32(vld1q_u32(data));
  switch (endian) {
    case 1: vst1q_u32(data, vreinterpretq_u32_u8(vrev16q_u8(bytes))); break;
    case 2: vst1q_u32(data, vreinterpretq_u32_u8(vrev32q_u8(bytes))); break;
    case 3: vst1q_u32(data, vreinterpretq_u32_u16(vrev32q_u16(vreinterpretq_u16_u8(bytes)))); break;
  }
#else
  for (unsigned c = 0; c < 4; ++c) {
    const uint32_t v = data[c];
    switch (endian) {
      case 1: data[c] = ((v << 8) & 0xFF00FF00u) | ((v >> 8) & 0x00FF00FFu); break;
      case 2: data[c] = ((v << 24) | ((v << 8) & 0x00FF0000u) |
                          ((v >> 8) & 0x0000FF00u) | (v >> 24)); break;
      case 3: data[c] = (v >> 16) | (v << 16); break;
    }
  }
#endif
}

inline bool VertexAttributeAbsurd(const float* values) {
#if defined(__aarch64__)
  // NaN also fails <=, matching the scalar finite check.
  return vminvq_u32(vcleq_f32(vabsq_f32(vld1q_f32(values)), vdupq_n_f32(1.0e12f))) == 0;
#else
  for (unsigned c = 0; c < 4; ++c) {
    if (!std::isfinite(values[c]) || std::fabs(values[c]) > 1.0e12f) return true;
  }
  return false;
#endif
}

}  // namespace rex::plume_renderer
