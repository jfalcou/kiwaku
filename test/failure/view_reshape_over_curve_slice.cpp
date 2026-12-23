//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - a shape cannot be given with a source that is a slice of a collection

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

int main()
{
  float ref[ 16 ] = {};
  auto  morton = kwk::view(kwk::source = ref, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);
  auto  slice  = morton[ kwk::slicer {0_c, 2_c, 1_c}, kwk::slicer {0_c, 4_c, 1_c} ];
  auto  v      = kwk::view(kwk::source = slice, kwk::of_shape = kwk::shape {4_c, 2_c});
}
