//======================================================================================================================
/**
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
**/
//======================================================================================================================
#include <kiwaku/kiwaku.hpp>
#include <iostream>

using namespace kwk::literals;

int main()
{
  // Tiling a layout : `pave` rewrites a tensor-tiled layout as a nested { grid, leftover } pair —
  // the full-tile grid (the tensor quotient) merged with the per-leaf leftover (the remainder).
  auto grid  = kwk::make_layout(kwk::shape {10_c}, kwk::row_major_order);
  auto block = kwk::make_layout(kwk::shape {3_c}, kwk::row_major_order);

  auto tiled = grid * block; // tensor product : 10 positions, each a block of 3
  std::cout << "tiled " << tiled << "\n";

  auto paved = kwk::pave(tiled, block); // 10 % 3 == 1 : one leftover element
  std::cout << "paved " << paved << "\n";

  // `overlap` takes the leading block (the direct-sum inverse) instead of the tensor quotient.
  auto overl = kwk::overlap(tiled, block);
  std::cout << "overl " << overl << "\n";

  // The CPO form applies the scheme to any layout through `layout[]` :
  auto t = kwk::tiles(kwk::shape {3_c}); // paving tiler with 3-element tiles
  std::cout << "tiles " << tiled[ t ] << "\n";
}
