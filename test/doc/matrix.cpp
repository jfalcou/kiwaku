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
  // A *matrix* is a 2-D collection : rows and columns, indexed as `m[ row, col ]`. Row-major is the
  // default layout, so consecutive elements along the last axis are contiguous in memory.
  float data[ 6 ] = {1, 2, 3, 4, 5, 6};

  auto  m         = kwk::view(kwk::source = data, kwk::shape {2_c, 3_c});
  std::cout << "matrix ndim " << m.ndim << " shape " << m->shape() << "\n";
  std::cout << "m[0,1] = " << m[ 0, 1 ] << "   m[1,2] = " << m[ 1, 2 ] << "\n";

  // The storage order is a setting : column-major transposes the physical layout.
  auto cm = kwk::view(kwk::source = data, kwk::shape {2_c, 3_c}, kwk::column_major_order);
  std::cout << "column-major m[1,1] = " << cm[ 1, 1 ] << "\n";

  // An owning matrix copies the source : value semantics, row-major by default.
  auto t = kwk::table(kwk::source = data, kwk::shape {2_c, 3_c});
  std::cout << "owning table " << t[ 0, 0 ] << " " << t[ 0, 1 ] << " " << t[ 1, 2 ] << "\n";
}
