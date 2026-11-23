//======================================================================================================================
/**
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
**/
//======================================================================================================================
#include <kiwaku/kiwaku.hpp>
#include <iostream>
#include <array>

using namespace kwk::literals;

int main()
{
  // A raw finder maps a key onto an index, returning the fallback on a miss.
  std::array<char, 3> keys = {'x', 'y', 'z'};
  auto                f    = kwk::associative(keys, std::size_t {1});

  std::cout << "x -> " << f.resolve('x') << ",  y -> " << f.resolve('y') << ",  z -> "
            << f.resolve('z') << ",  q(miss) -> " << f.resolve('q') << "\n";

  // find_key resolves through a finder stage tuple the same way.
  auto rules = kumi::tuple {f};
  std::cout << "find_key(z) -> " << kwk::find_key('z', rules) << ",  find_key(42) -> "
            << kwk::find_key(42, rules) << "\n";

  // A finder-backed table is an associative_collection addressed by key.
  std::array<float, 3> ref = {0.f, 1.f, 2.f};
  auto                 a   = kwk::table(kwk::source   = ref,
                                        kwk::of_shape = kwk::shape {3_c},
                                        kwk::finder   = kwk::associative(keys, std::size_t {2}));
  std::cout << "associative size " << a->size() << "\n";
}
