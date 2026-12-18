//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - a finder has more keys than its collection has elements

#include <kiwaku/kiwaku.hpp>
#include <array>

using namespace kwk::literals;

int main()
{
  std::array<float, 2> ref  = {0.f, 1.f};
  std::array<int, 3>   keys = {10, 20, 30};
  auto                 a    = kwk::view(
      kwk::source = ref, kwk::of_shape = kwk::shape {2_c}, kwk::finder = kwk::associative(keys, 0));
}
