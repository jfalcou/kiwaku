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
  // A view over a C array with a Clamp boundary : out-of-range positions project onto [0, extent).
  float data[ 5 ] = {1, 2, 3, 4, 5};
  auto  v         = kwk::view(kwk::source = data, kwk::shape {5_c}, kwk::clamp);

  std::cout << "clamp:  -1 -> " << v[ -1 ] << "   5 -> " << v[ 5 ] << "\n"; // both clamp to 1

  // Wrap folds positions back onto [0, extent) periodically.
  auto w = kwk::view(kwk::source = data, kwk::shape {5_c}, kwk::wrap);
  std::cout << "wrap:   -1 -> " << w[ -1 ] << "   5 -> " << w[ 5 ] << "\n"; // 5, 1

  // Mirror reflects positions inside [0, extent).
  auto m = kwk::view(kwk::source = data, kwk::shape {5_c}, kwk::mirror);
  std::cout << "mirror: -1 -> " << m[ -1 ] << "   7 -> " << m[ 7 ] << "\n";

  // 2-D reads apply the boundary component-wise.
  float grid[ 4 ] = {0, 1, 2, 3};
  auto  g         = kwk::view(kwk::source = grid, kwk::shape {2_c, 2_c}, kwk::clamp);
  std::cout << "2-D clamp[ -1, -1 ] -> " << g[ -1, -1 ] << "\n"; // clamps to 0
  std::cout << "2-D clamp[  2,  3 ] -> " << g[ 2, 3 ] << "\n";   // clamps to 3

  // The same mapping runs standalone through the composed pipeline : `kwk::clamp | kwk::affine`
  // folds the boundary then flattens the (shifted) position against the stride into a flat offset.
  constexpr auto view = kwk::clamp | kwk::affine;
  std::cout << "resolve[ -1 ] -> "
            << view.resolve(kumi::tuple {-1}, kwk::shape {5_c}, kwk::stride {1_c})
            << "\n"; // clamps to 0
  std::cout << "resolve[  5 ] -> "
            << view.resolve(kumi::tuple {5}, kwk::shape {5_c}, kwk::stride {1_c})
            << "\n"; // clamps to 4
}
