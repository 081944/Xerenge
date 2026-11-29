#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace rex::plume_renderer {

// Within one indexed draw a source index always produces the same vertex,
// including hand-instancing: its register inputs are reset from that index.
// Keep the output index, not guest data or a pointer that can outlive a draw.
// A collision only evicts an entry and causes another decode.
class VertexReuseTable {
 public:
  struct Entry {
    uint32_t source = 0;
    uint32_t output = 0;
    uint32_t fetched = 0;
    uint32_t generation = 0;
  };

  void Begin() {
    if (++generation_ == 0) {
      entries_.fill({});
      generation_ = 1;
    }
  }

  const Entry* Find(uint32_t source) const {
    const Entry& e = entries_[Slot(source)];
    return e.generation == generation_ && e.source == source ? &e : nullptr;
  }

  void Store(uint32_t source, uint32_t output, uint32_t fetched) {
    entries_[Slot(source)] = {source, output, fetched, generation_};
  }

 private:
  static size_t Slot(uint32_t source) { return (source * 0x9E3779B9u) >> 22; }
  std::array<Entry, 1024> entries_{};
  uint32_t generation_ = 0;
};

}  // namespace rex::plume_renderer
