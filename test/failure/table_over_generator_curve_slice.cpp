//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - a slice of a collection read along a curve is not a source of a table

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

int main()
{
  auto g = kwk::generator([](kwk::config::position_type k) noexcept { return static_cast<int>(k); },
                          kwk::shape {4_c, 4_c},
                          kwk::traversal = kwk::morton);
  auto slice = g[ kwk::slicer {0_c, 2_c, 1_c}, kwk::slicer {2_c, 4_c, 1_c} ];
  auto t     = kwk::table(kwk::source = slice);
}
