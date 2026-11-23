//======================================================================================================================
/**
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
**/
//======================================================================================================================
#include <kiwaku/kiwaku.hpp>
#include <iostream>
#include <array>

using namespace kwk::literals;

int main()
{
  // The traversal setting orders a logical position onto a flat element offset. The affine sink
  // (the default) is the inner product of the (flattened) index tuple with the stride; a nonzero
  // origin is supplied through `kwk::base_index = kwk::fortran_index`, folded into the pipeline's
  // leading origin shift (logical n onto physical n - 1).
  std::array<float, 6> data = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};

  // A 1-based origin maps each logical (i, j) onto physical (i-1, j-1) -> flat (i-1)*3 + (j-1).
  auto                 g =
      kwk::table(kwk::source = data, kwk::shape {2_c, 3_c}, kwk::base_index = kwk::fortran_index);

  std::cout << "grid " << g->shape() << " :\n";
  for(std::ptrdiff_t i = 1; i <= 2; ++i)
    for(std::ptrdiff_t j = 1; j <= 3; ++j)
      std::cout << "  g[" << i << "," << j << "] = " << g[ i, j ] << "\n";

  // Multi-dimensional positions address the same flat storage the traversal computes.
  std::cout << "flat [2,3] -> " << g[ 2, 3 ] << "  [1,1] -> " << g[ 1, 1 ] << "\n";

  // A parametric sink orders the same buffer along a space-filling curve : the 2x2 morton Z-order
  // lays the leaves 0 1 / 2 3, so [1,0] (code 2) lands on the third element.
  std::array<float, 4> z = {1.f, 2.f, 3.f, 4.f};
  auto h = kwk::table(kwk::source = z, kwk::shape {2_c, 2_c}, kwk::traversal = kwk::morton);
  std::cout << "morton [0,1] -> " << h[ 0, 1 ] << "  [1,0] -> " << h[ 1, 0 ] << "\n";
}
