//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - each field of a list of records is a flat list or has one level

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

int main()
{
  auto t = kwk::table(
      {
          {   {1, 2, 3, 4},     {5, 6, 7, 8}},
          {{9, 10, 11, 12}, {13, 14, 15, 16}}
  },
      kwk::shape {2_c, 2_c, 2_c},
      kwk::as<kumi::tuple<int, int>>());
}
