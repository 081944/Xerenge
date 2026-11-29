#include "plume_renderer/vertex_words.h"
#include <array>
#include <bit>
#include <cstdlib>
#include <iostream>
#include <random>

using namespace rex::plume_renderer;
uint32_t ScalarSwap(uint32_t v, unsigned mode) {
  switch (mode) {
    case 1: return ((v << 8) & 0xFF00FF00u) | ((v >> 8) & 0x00FF00FFu);
    case 2: return __builtin_bswap32(v);
    case 3: return (v >> 16) | (v << 16);
    default: return v;
  }
}
bool ScalarAbsurd(const float* p) {
  for (unsigned i = 0; i < 4; ++i)
    if (!std::isfinite(p[i]) || std::fabs(p[i]) > 1.0e12f) return true;
  return false;
}
int main() {
  std::mt19937 random(2026);
  for (unsigned i = 0; i < 200000; ++i) {
    std::array<uint32_t, 4> src;
    std::array<float, 4> floats;
    for (unsigned c = 0; c < 4; ++c) {
      src[c] = random();
      floats[c] = std::bit_cast<float>(src[c]);
    }
    if (VertexAttributeAbsurd(floats.data()) != ScalarAbsurd(floats.data())) std::abort();
    for (unsigned n = 0; n <= 4; ++n) {
      for (unsigned mode = 0; mode < 5; ++mode) {
        auto got = src;
        for (unsigned c = n; c < 4; ++c) got[c] = 0;
        auto expected = got;
        for (auto& word : expected) word = ScalarSwap(word, mode);
        SwapVertexWords(got.data(), mode);
        if (got != expected) std::abort();
      }
    }
  }
  const uint32_t edges[] = {0, 0x80000000, 0x7f800000, 0xff800000, 0x7fc00000,
                            0x7f800001, 1, 0x007fffff, 0x7f7fffff,
                            std::bit_cast<uint32_t>(1.0e12f),
                            std::bit_cast<uint32_t>(-1.0e12f)};
  for (auto edge : edges) {
    for (unsigned c = 0; c < 4; ++c) {
      std::array<float, 4> values{};
      values[c] = std::bit_cast<float>(edge);
      if (VertexAttributeAbsurd(values.data()) != ScalarAbsurd(values.data())) std::abort();
    }
  }
  std::cout << "5 million endian/partial-attribute cases and 200000 float vectors passed\n";
}
