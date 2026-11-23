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
  // An *associative* collection is addressed by key rather than by position : a finder maps each
  // key onto an index, routing a memory-backed (or function-defined) space of values. Keys form the
  // "set", values the associated "map".

  // The raw finder : `kwk::associative(keys, fallback)`. `resolve` returns the matched index or the
  // self-responsible fallback on a miss.
  std::array<char, 3> keys = {'x', 'y', 'z'};
  auto                f    = kwk::associative(keys, std::size_t {2});
  std::cout << "resolve x -> " << f.resolve('x') << "  y -> " << f.resolve('y') << "  q(miss) -> "
            << f.resolve('q') << "\n";

  // A finder-keyed table : values live in a region addressed through the key-to-index map.
  std::array<float, 3> vals = {0.f, 1.f, 2.f};
  auto                 a    = kwk::table(kwk::source   = vals,
                                         kwk::of_shape = kwk::shape {3_c},
                                         kwk::finder   = kwk::associative(keys, std::size_t {2}));
  std::cout << "associative size " << a->size() << "\n";

  // The classification is part of the type : associative, never positionally indexable.
  static_assert(kwk::concepts::associative_collection<decltype(a)>);
  static_assert(!kwk::concepts::indexable_collection<decltype(a)>);
}
