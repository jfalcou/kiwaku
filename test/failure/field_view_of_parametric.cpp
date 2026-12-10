//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - a field view over a parametric traversal is not yet supported

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

int main()
{
  using K       = kumi::tuple<int, int>;
  K    pp[ 16 ] = {};
  auto t        = kwk::view(kwk::source = pp,
                            kwk::shape {4_c, 4_c},
                            kwk::storage_order = kwk::order::column_major,
                            kwk::traversal     = kwk::morton);
  auto f        = kwk::get<0>(t);
}
