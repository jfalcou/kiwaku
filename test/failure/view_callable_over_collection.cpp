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
  float ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  coll     = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});
  auto  v        = kwk::view(kwk::source = coll, kwk::callable = [](auto) -> float { return 0.f; });
}
