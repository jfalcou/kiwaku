//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - a table of records read along a curve cannot be filled from a source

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
