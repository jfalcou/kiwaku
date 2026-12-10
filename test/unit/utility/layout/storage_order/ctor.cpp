//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

TTS_CASE("Storage order : construction keeps an empty, EBO-able value")
{
  using kwk::storage_order;

  auto so1 = (storage_order = [](auto i, auto) { return i; });

  TTS_EQUAL(sizeof(so1), 1UL);
};
