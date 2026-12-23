//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - a base index is negative

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

int main() { auto origin = (kwk::base_index = -1_c); }
