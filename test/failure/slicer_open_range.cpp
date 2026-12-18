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
  for(auto i: kwk::slicer {2, kwk::_, kwk::_}) static_cast<void>(i);
}
