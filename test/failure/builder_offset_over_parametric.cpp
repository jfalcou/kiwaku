//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - kwk::offset cannot be given with a source read along a curve

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

int main()
{
  float ref[ 4 ] = {1.f, 2.f, 3.f, 4.f};
  auto  morton = kwk::view(kwk::source = ref, kwk::shape {2_c, 2_c}, kwk::traversal = kwk::morton);
  auto  v      = kwk::builder(kwk::options {kwk::source = morton, kwk::offset = 1});
}
