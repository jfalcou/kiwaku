//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - a base index is outside the range of kwk::config::index_type

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

int main() { auto origin = (kwk::base_index = 18446744073709551615_c); }
