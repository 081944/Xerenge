#include "plume_renderer/shared_words.h"
#include <cstdlib>
#include <iostream>
#include <thread>
#include <vector>

using rex::plume_renderer::SharedWords;
void Check(bool ok) { if (!ok) std::abort(); }

int main() {
  SharedWords<1024> zero;
  const auto& read_zero = zero;
  for (auto word : static_cast<SharedWords<1024>::Words>(zero)) Check(word == 0);
  auto a = zero;
  a[5] = 17;
  Check(read_zero[5] == 0);
  auto b = a;
  b.data()[5] = 23;
  Check(std::as_const(a)[5] == 17 && std::as_const(b)[5] == 23);
  b.fill(0);
  Check(std::as_const(b).data() == read_zero.data());
  SharedWords<1024>::Words words{};
  words[9] = 42;
  SharedWords<1024> last, first, second;
  first.AssignFresh(words.data(), last);
  second.AssignShared(words.data(), last);
  Check(std::as_const(first).data() == std::as_const(second).data());
  second[9] = 99;
  Check(std::as_const(first)[9] == 42 && std::as_const(last)[9] == 42);
  second.ShareWith(last);
  second.fill(7);
  Check(std::as_const(last)[9] == 42 && std::as_const(second)[9] == 7);
  first.AssignFresh(words.data(), first);
  Check(std::as_const(first)[9] == 42);
  SharedWords<1024> zeros_shared;
  words.fill(0);
  first.AssignShared(words.data(), zeros_shared);
  Check(std::as_const(first).data() == read_zero.data());
  // Readers retain immutable snapshots while independent owners detach them.
  std::vector<std::thread> threads;
  for (int t = 0; t < 4; ++t) {
    threads.emplace_back([last, zero] {
      for (int i = 0; i < 20000; ++i) {
        auto copy = last;
        copy[9] = i;
        Check(std::as_const(last)[9] == 42);
        auto blank = zero;
        blank.data()[0] = i;
        Check(std::as_const(zero)[0] == 0);
      }
    });
  }
  for (auto& thread : threads) thread.join();
  std::cout << "SharedWords zero, sharing, detachment and concurrent lifetime checks passed\n";
}
