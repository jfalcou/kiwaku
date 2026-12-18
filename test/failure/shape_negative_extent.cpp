//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - an extent is negative or out of the range of the size type

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

int main() { kwk::shape s {4_c, -1_c}; }
