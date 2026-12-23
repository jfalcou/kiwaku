//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - kwk::offset cannot be given with a source that has a finder

#include <kiwaku/kiwaku.hpp>
#include <array>
#include <cstddef>

using namespace kwk::literals;

int main()
{
  std::array<float, 4>       ref  = {0.f, 1.f, 2.f, 3.f};
  std::array<std::size_t, 4> keys = {10, 20, 30, 40};
  auto                       a = kwk::table(kwk::source   = ref,
                                            kwk::of_shape = kwk::shape {4_c},
                                            kwk::finder = kwk::associative(keys, std::size_t {3}));
  auto v = kwk::table(kwk::source = a, kwk::offset = 1, kwk::of_shape = kwk::shape {2_c});
}
