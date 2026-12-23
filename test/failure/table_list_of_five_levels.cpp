//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - an initializer list given to kwk::table has at most 4 levels

#include <kiwaku/kiwaku.hpp>

using level1 = std::initializer_list<int>;
using level2 = std::initializer_list<level1>;
using level3 = std::initializer_list<level2>;
using level4 = std::initializer_list<level3>;
using level5 = std::initializer_list<level4>;

int main()
{
  level5 list = {{{{{1}}}}};
  auto   t    = kwk::table(list);
}
