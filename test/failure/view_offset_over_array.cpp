//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - kwk::offset needs a collection source to anchor against

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

int main()
{
  float ref[ 4 ] = {1.f, 2.f, 3.f, 4.f};
  auto  v        = kwk::view(kwk::source = ref, kwk::offset = 1);
}
