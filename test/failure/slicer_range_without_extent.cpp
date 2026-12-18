//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - the indices of this slicer depend on the extent it is applied to

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

int main()
{
  for(auto i: kwk::last(2)) static_cast<void>(i);
}
