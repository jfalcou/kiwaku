//======================================================================================================================
/**
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
**/
//======================================================================================================================
#include <kiwaku/kiwaku.hpp>
#include <iostream>
#include <vector>

using namespace kwk::literals;

//======================================================================================================================
// Iterating a collection with `->indexes(dim)` : the enumerable index range of one dimension.
// Nest the ranges to scan the whole domain; the nesting picks the visit order, the storage order
// decides where each logical position lives in memory (not which positions exist).
//======================================================================================================================

int main()
{
  // A 1D collection : indexes(0) walks every element in order.
  int const src[ 4 ] = {10, 20, 30, 40};
  auto      v        = kwk::view(kwk::source = src, kwk::shape {4_c});

  std::cout << "1D scan : ";
  for(auto i: v->indexes(0)) std::cout << v[ i ] << " ";
  std::cout << "\n";

  // A 2D collection : nesting indexes(0) (rows) then indexes(1) (columns) is the row-major scan.
  auto m = kwk::table(kwk::source = std::vector<int> {0, 1, 2, 3, 4, 5}, kwk::shape {2_c, 3_c});
  std::cout << "row-major scan : ";
  for(auto i: m->indexes(0))
    for(auto j: m->indexes(1)) std::cout << m[ i, j ] << " ";
  std::cout << "\n";

  // Swapping the nesting scans the same cells column-major — the index sets are identical, only
  // the visit order changes. This holds whatever the storage order option of the collection.
  std::cout << "column-major scan : ";
  for(auto j: m->indexes(1))
    for(auto i: m->indexes(0)) std::cout << m[ i, j ] << " ";
  std::cout << "\n";

  // Slicing an index range iterates a sub-domain : a strided hop, then a bounded window.
  std::cout << "strided : ";
  for(auto i: v->indexes(0)[ kwk::slicer {1, 4, 2} ]) std::cout << v[ i ] << " ";
  std::cout << "\n";

  std::cout << "middle only : ";
  for(auto i: v->indexes(0)[ kwk::between(1, 3) ]) std::cout << v[ i ] << " ";
  std::cout << "\n";
}
