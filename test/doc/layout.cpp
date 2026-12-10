//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#include <kiwaku/kiwaku.hpp>
#include <iostream>

using namespace kwk::literals;

int main()
{
  // A 2D shape, with row-major canonical stride
  auto shp  = kwk::shape {3_c, 4_c};
  auto strd = kwk::to_stride(shp, kwk::order::row_major);

  std::cout << "shape  " << shp << "\n";  // (3, 4)
  std::cout << "stride " << strd << "\n"; // (4, 1)
  std::cout << "size   " << shp.size() << "\n";
  std::cout << "cosize " << strd.cosize(shp) << "\n";

  // Assemble a layout from its shape and stride and check compactness
  auto lay = kwk::make_layout(shp, strd);
  std::cout << "layout " << lay.shape() << " : " << lay.stride() << "\n";
  std::cout << "compact " << kwk::is_compact(lay) << "\n";

  // Layout algebra : tensor product and its inverse, block sum
  auto block = kwk::make_layout(kwk::shape {2_c, 3_c}, kwk::order::row_major);
  auto grid  = kwk::make_layout(kwk::shape {2_c, 2_c}, kwk::order::row_major);

  auto tiled = grid * block; // tensor (direct) product
  std::cout << "tensor  " << tiled.shape() << " : " << tiled.stride() << "\n";
  std::cout << "back    " << (tiled / block).shape() << " : " << (tiled / block).stride() << "\n";

  auto summed = grid + block; // block-diagonal sum
  std::cout << "merged  " << summed.shape() << "\n";

  std::cout << "flatten " << tiled.coalesce().shape() << " : " << tiled.coalesce().stride() << "\n";

  // A sub-view offset : `kwk::offset = n` anchors a view over a collection source at flat
  // element n of the source (the built view borrows the source's region from that element on).
  float data[ 6 ] = {0.f, 1.f, 2.f, 3.f, 4.f, 5.f};
  auto  coll      = kwk::view(kwk::source = data, kwk::shape {2_c, 3_c});
  auto  sub       = kwk::view(kwk::source = coll, kwk::shape {3_c}, kwk::offset = 2);
  std::cout << "offset  : sub[0] " << sub[ 0 ] << " = data[2] " << data[ 2 ] << "\n";
}
