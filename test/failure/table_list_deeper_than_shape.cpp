//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - an initializer list has at most one level per extent of the shape

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

int main()
{
  auto t = kwk::table(
      {
          {1, 2, 3},
          {4, 5, 6}
  },
      kwk::shape {6_c});
}
