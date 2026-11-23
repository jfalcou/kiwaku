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
  // A slicer selects a sub-range of indices : start, stop, step. It is itself an iterable range.
  auto even = kwk::slicer {0_c, 6_c, 2_c}; // indices 0, 2, 4
  std::cout << "slicer{0,6,2} indices: ";
  for(auto i: even) std::cout << i << " ";
  std::cout << "\n";

  // Convenience slicers express common sub-ranges, then reshape a shape accordingly.
  auto head = kwk::first(3); // indices 0, 1, 2
  auto shp  = kwk::shape {7};
  std::cout << "first(3) indices: ";
  for(auto i: head) std::cout << i << " ";
  std::cout << "\n";
  std::cout << "reshape(shape{7}, first(3)) -> " << kwk::reshape(shp, head) << "\n";

  // A strided sub-view : data[x[0]], data[x[2]], ... with x from the slicer.
  float data[ 6 ] = {0, 1, 2, 3, 4, 5};
  auto  v         = kwk::view(kwk::source = data, kwk::shape {6_c});
  std::cout << "even elements: ";
  for(auto i: even) std::cout << v[ i ] << " ";
  std::cout << "\n";
}
