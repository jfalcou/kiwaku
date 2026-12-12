//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - a constant operand is out of the range of std::ptrdiff_t

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

int main() { auto c = 18446744073709551615_c + 1_c; }
