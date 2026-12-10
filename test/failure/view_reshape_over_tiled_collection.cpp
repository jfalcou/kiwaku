//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - a reshape over a collection source needs a flat base

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

int main()
{
  float ref[ 12 ] = {};
  auto  base      = kwk::table(kwk::source = ref,
                               kwk::shape {
                                   3_c, kwk::shape {2_c, 2_c}
  });
  auto  v         = kwk::view(kwk::source = base, kwk::shape {12_c});
}
