#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <utility>

namespace rex::plume_renderer {

// A draw's constant words, shared between copies of its snapshot and copied
// only when one of them is written. A snapshot carries 9 KB of these, and a
// thousand snapshots a frame were copied three and four times over - into the
// ring, out of it, into the frame's batch and into the last frame's - which
// was most of what the present thread did on a laptop. The interface is
// std::array's, so what reads them is unchanged; reading through a const
// snapshot never copies.
template <size_t N>
class SharedWords {
 public:
  using Words = std::array<uint32_t, N>;

  // Null represents immutable zero words, without a shared reference count.
  // Thousands of snapshots are created/freed on different threads each frame;
  // owning one global zero block made them contend on the same cache line.
  SharedWords() = default;
  SharedWords(const Words& words) : words_(std::make_shared<Words>(words)) {}
  SharedWords& operator=(const Words& words) {
    words_ = std::make_shared<Words>(words);
    return *this;
  }
  operator Words() const { return Read(); }

  // The words at src - as last's block when they are the same, which they
  // mostly are from one draw to the next; last then follows the new block.
  // A fresh 9 KB copy per draw was a quarter of the title's thread on the
  // Pixel, the allocator returning the memory included.
  void AssignShared(const uint32_t* src, SharedWords& last) {
    if (std::memcmp(std::as_const(last).data(), src, sizeof(Words)) == 0) {
      words_ = last.words_;
      return;
    }
    auto fresh = std::make_shared_for_overwrite<Words>();
    std::memcpy(fresh->data(), src, sizeof(Words));
    words_ = fresh;
    last.words_ = std::move(fresh);
  }

  // A fresh block of the words at src, known to differ from last's; last then
  // follows it. AssignShared without the compare.
  void AssignFresh(const uint32_t* src, SharedWords& last) {
    auto fresh = std::make_shared_for_overwrite<Words>();
    std::memcpy(fresh->data(), src, sizeof(Words));
    words_ = fresh;
    last.words_ = std::move(fresh);
  }

  // last's block, known to hold the same words.
  void ShareWith(const SharedWords& last) { words_ = last.words_; }

  static constexpr size_t size() { return N; }
  const uint32_t* data() const { return Read().data(); }
  uint32_t* data() {
    Detach();
    return words_->data();
  }
  const uint32_t& operator[](size_t i) const { return Read()[i]; }
  uint32_t& operator[](size_t i) {
    Detach();
    return (*words_)[i];
  }
  void fill(uint32_t value) {
    if (value == 0) {
      words_.reset();
      return;
    }
    Detach();
    words_->fill(value);
  }

 private:
  static const Words& Zeroes() {
    static constexpr Words zeroes{};
    return zeroes;
  }
  const Words& Read() const { return words_ ? *words_ : Zeroes(); }
  // The first write materializes the immutable zeroes; shared nonzero blocks
  // detach before a write so readers on other threads keep their snapshot.
  void Detach() {
    if (!words_ || words_.use_count() != 1) {
      words_ = std::make_shared<Words>(Read());
    }
  }

  std::shared_ptr<Words> words_;
};

}  // namespace rex::plume_renderer

