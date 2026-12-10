//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - this option is not allowed over a collection source

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

int main()
{
  float ref[ 3 ] = {1.f, 2.f, 3.f};
  auto  base     = kwk::view(kwk::source = ref, kwk::shape {3_c}, kwk::clamp);
  auto  v        = kwk::view(kwk::source = base, kwk::boundary = kwk::mirror);
}
