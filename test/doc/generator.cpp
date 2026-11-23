//======================================================================================================================
/**
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
**/
//======================================================================================================================
#include <kiwaku/kiwaku.hpp>
#include <iostream>

using namespace kwk::literals;

// A generator is any callable mapping a flat index to a value : the collection never allocates,
// the function IS the storage.
constexpr auto ramp = [](auto n) { return static_cast<int>(n) * 2; };

int            main()
{
  // No source : the builder derives shape from the callable and computes values on the fly.
  auto g = kwk::generator(ramp, kwk::shape {5_c});

  std::cout << "ndim " << g->ndim << " size " << g->size() << "\n";
  for(std::ptrdiff_t i = 0; i < static_cast<std::ptrdiff_t>(g->size()); ++i)
    std::cout << g[ i ] << " ";
  std::cout << "\n";

  // A constant generator : every read yields the same value.
  auto one      = [](auto...) { return 1.0; };
  auto constant = kwk::generator(one, kwk::shape {3_c});
  std::cout << constant[ 0 ] << " " << constant[ 1 ] << " " << constant[ 2 ] << "\n";

  // Boundaries compose with the callable through the same staged accessor pipeline.
  auto wrapped = kwk::generator(ramp, kwk::shape {4_c}, kwk::wrap);
  std::cout << "tile 4 -> " << wrapped[ 4 ] << "   tile -1 -> " << wrapped[ -1 ] << "\n";
}
