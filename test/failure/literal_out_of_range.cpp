//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - an integer literal does not fit in std::uint64_t

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

int main()
{
  auto c = 18'446'744'073'709'551'616_c;
  return static_cast<int>(c.value);
}
