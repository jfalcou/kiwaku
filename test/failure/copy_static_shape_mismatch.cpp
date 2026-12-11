//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - kwk::copy needs an output and an input of the same shape

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

int main()
{
  float src[ 6 ] = {};
  float dst[ 6 ] = {};
  auto  vs       = kwk::view(kwk::source = src, kwk::shape {2_c, 3_c});
  auto  vd       = kwk::view(kwk::source = dst, kwk::shape {3_c, 2_c});
  kwk::copy(vd, vs);
}
