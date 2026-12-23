//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - the denominator of a kwk::ratio is 0

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

int main()
{
  auto bound = kwk::end / 0_c;
  return static_cast<int>(bound(4));
}
