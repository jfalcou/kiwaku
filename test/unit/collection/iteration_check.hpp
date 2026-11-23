//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#pragma once

#include <kiwaku/kiwaku.hpp>
#include <vector>

namespace
{
  // Mark every leaf of `c` visited via `for_each` and assert the count and full coverage.
  template<typename Collection> void check_for_each_once(Collection const& c)
  {
    std::vector<char> visited(static_cast<std::size_t>(c->size()), 0);
    std::size_t       count = 0;
    kwk::__::for_each(
        [ & ](auto... idxs)
        {
          visited[ static_cast<std::size_t>(c[ idxs... ]) ] = 1;
          ++count;
        },
        c->shape());
    TTS_EQUAL(count, static_cast<std::size_t>(c->size()));
    for(char b: visited) TTS_EQUAL(b == 1, true);
  }
}
