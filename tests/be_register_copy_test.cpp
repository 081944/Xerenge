#include "plume_renderer/be_register_copy.h"
#include <array>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <random>

using rex::plume_renderer::CopyBeRegisterChanged;

__attribute__((noinline)) bool Scalar(uint32_t* dst, const uint8_t* src) {
  bool changed = false;
  for (unsigned c = 0; c < 4; ++c) {
    uint32_t value;
    std::memcpy(&value, src + c * 4, 4);
    value = __builtin_bswap32(value);
    if (dst[c] != value) { dst[c] = value; changed = true; }
  }
  return changed;
}
__attribute__((noinline)) bool Vector(uint32_t* dst, const uint8_t* src) {
  return CopyBeRegisterChanged(dst, src);
}

int main() {
  std::mt19937 rng(1234);
  std::array<uint8_t, 32> bytes;
  for (int offset = 0; offset < 16; ++offset) {
    for (int trial = 0; trial < 10000; ++trial) {
      for (auto& b : bytes) b = uint8_t(rng());
      std::array<uint32_t, 6> scalar{}, vector{};
      scalar[0] = vector[0] = 0x12345678;
      scalar[5] = vector[5] = 0x87654321;
      for (int i = 1; i < 5; ++i) scalar[i] = vector[i] = rng();
      bool a = Scalar(scalar.data() + 1, bytes.data() + offset);
      bool b = Vector(vector.data() + 1, bytes.data() + offset);
      if (a != b || scalar != vector || Vector(vector.data() + 1, bytes.data() + offset)) std::abort();
      bytes[offset + trial % 16] ^= 1;
      a = Scalar(scalar.data() + 1, bytes.data() + offset);
      b = Vector(vector.data() + 1, bytes.data() + offset);
      if (!a || !b || scalar != vector) std::abort();
    }
  }
  std::cout << "160000 unaligned, changed/unchanged and boundary cases passed\n";
  std::array<uint8_t, 1024> src;
  std::array<uint32_t, 256> dst{};
  for (auto& b : src) b = uint8_t(rng());
  for (auto fn : {Scalar, Vector}) {
    uint64_t changes = 0;
    auto start = std::chrono::steady_clock::now();
    for (unsigned frame = 0; frame < 300000; ++frame) {
      src[(frame % 64) * 16] ^= 1;
      for (unsigned r = 0; r < 64; ++r) changes += fn(dst.data() + r * 4, src.data() + r * 16);
    }
    auto us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start).count();
    std::cout << (fn == Scalar ? "scalar " : "NEON ") << us << " us, changes " << changes << '\n';
  }
}
