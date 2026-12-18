//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - a stage before the sink returns integral coordinates

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

int main()
{
  float ref[ 4 ] = {1.f, 2.f, 3.f, 4.f};
  auto  same     = [](auto const& p, auto const&) { return p; };
  auto  v        = kwk::view(kwk::source = ref, kwk::shape {4_c}, kwk::continuous = same);
  auto  e        = v[ 1.5 ];
}
