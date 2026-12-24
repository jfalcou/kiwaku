//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - a base index has one origin, or one origin per axis

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

int main()
{
  float data[ 6 ] = {};
  auto  v         = kwk::view(
      kwk::source = data, kwk::shape {2_c, 3_c}, kwk::base_index = kumi::tuple {1_c, 2_c, 3_c});
  return static_cast<int>(sizeof(v));
}
