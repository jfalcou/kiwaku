//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - a parametric product table cannot be populated

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

int main()
{
  auto t = kwk::table(
      {
          {1, 2, 3, 4},
          {5, 6, 7, 8}
  },
      kwk::shape {4_c},
      kwk::as<kumi::tuple<int, int>>(),
      kwk::traversal = kwk::morton);
}
