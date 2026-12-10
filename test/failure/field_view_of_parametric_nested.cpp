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
  using K      = kumi::tuple<int, int>;
  using S      = kwk::shape<kwk::shape(2_c, kwk::shape(2_c))>;
  K    pp[ 4 ] = {};
  auto t       = kwk::view(kwk::source        = pp,
                           kwk::of_shape      = S {},
                           kwk::storage_order = kwk::order::column_major,
                           kwk::traversal     = kwk::morton);
  auto f       = kwk::get<0>(t);
}
