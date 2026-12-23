//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - a character of the literal is not a digit of its base

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

int main()
{
  auto c = 1e3_c;
  return static_cast<int>(c.value);
}
