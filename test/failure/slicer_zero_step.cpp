//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - the step of a slicer is not zero

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

int main() { auto s = kwk::slicer {0_c, 4_c, 0_c}; }
