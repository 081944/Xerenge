#include "plume_renderer/vertex_reuse.h"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <random>
#include <vector>

using rex::plume_renderer::VertexReuseTable;
using Vertex = std::array<uint32_t, 80>;

// A deterministic decoder with draw-specific state, hand-instance inputs,
// unused zero attributes and diagnostic fetch counts. Compare the entire
// emitted non-indexed stream, including duplicates and hash-table collisions.
Vertex Decode(uint32_t source, uint32_t draw) {
  Vertex v{};
  for (uint32_t a = 0; a < 11; ++a) {
    v[a * 4] = (source % 17) * (a + 1) + draw;
    v[a * 4 + 1] = source / 17;
    v[a * 4 + 2] = source ^ (a * 0x1234567u);
    v[a * 4 + 3] = draw;
  }
  v[76] = source;
  return v;
}

int main() {
  VertexReuseTable table;
  std::mt19937 random(16167);
  uint64_t reused = 0;
  for (uint32_t draw = 0; draw < 1000; ++draw) {
    table.Begin();
    std::vector<Vertex> output;
    const uint32_t base = random();
    uint32_t fetched = 0, expected_fetched = 0;
    for (uint32_t i = 0; i < 2048; ++i) {
      uint32_t source;
      switch (draw % 4) {
        case 0: source = base + random() % 128; break;
        case 1: source = random(); break;
        case 2: source = i % 2 ? 0 : std::numeric_limits<uint32_t>::max(); break;
        default: source = base + (random() % 2048) * 1024; break;
      }
      const Vertex expected = Decode(source, draw);
      const uint32_t reads = 1 + (source & 1);
      if (const auto* hit = table.Find(source)) {
        if (hit->output >= output.size()) std::abort();
        output.push_back(output[hit->output]);
        fetched += hit->fetched;
        ++reused;
      } else {
        output.push_back(Decode(source, draw));
        table.Store(source, i, reads);
        fetched += reads;
      }
      expected_fetched += reads;
      if (output.back() != expected || fetched != expected_fetched) std::abort();
    }
  }
  if (reused < 100000) std::abort();
  std::cout << "2048000 emitted vertices match reference across draws, collisions, instancing and full-width indices; "
            << reused << " decodes reused\n";
}
