//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - a collection source has its own accessor, callable, and finder

#include <kiwaku/kiwaku.hpp>
#include <array>
#include <cstddef>

using namespace kwk::literals;

int main()
{
  float              ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto               coll     = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});
  std::array<int, 6> keys     = {0, 1, 2, 3, 4, 5};
  auto v = kwk::view(kwk::source = coll, kwk::finder = kwk::associative(keys, std::size_t {0}));
}
