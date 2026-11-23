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
  // A friend view borrows memory : no ownership, zero copy.
  float data[ 6 ] = {1, 2, 3, 4, 5, 6};
  auto  v         = kwk::view(kwk::source = data, kwk::shape {2_c, 3_c});

  std::cout << "view ndim " << v.ndim << " size " << v->size() << "\n";
  std::cout << "shape " << v->shape() << "\n";

  // Subscripting : v[ i, j ] reads logical position (i, j).
  for(int i = 0; i < 2; ++i)
    for(int j = 0; j < 3; ++j) v[ i, j ] *= 10.f; // views are writable through non-const sources

  for(int i = 0; i < 6; ++i) std::cout << data[ i ] << " ";
  std::cout << "\n";

  // A table OWNS its memory : no source given, storage is deduced and allocated.
  auto t = kwk::table(kwk::shape {4_c});
  t[ 0 ] = 10.f;
  t[ 1 ] = 20.f;
  t[ 2 ] = 30.f;
  t[ 3 ] = 40.f;
  std::cout << "table size " << t->size() << " : " << t[ 1 ] << "\n";

  // A constant source yields a read-only collection (write would not compile).
  float const cdata[ 2 ] = {7.f, 8.f};
  auto        c          = kwk::table(kwk::source = cdata, kwk::shape {2_c});
  std::cout << "const table " << c[ 0 ] << " " << c[ 1 ] << "\n";

  // A braced initializer list builds an owning table with a deduced N-D shape.
  // Flat lists give a 1D table; nested lists give 2D (and 3D) tables.
  auto f = kwk::table({1, 2, 3});
  auto m = kwk::table({
      {1, 2, 3},
      {4, 5, 6}
  });
  std::cout << "flat table  shape " << f->shape() << " : " << f[ 2 ] << "\n";
  std::cout << "2D table    shape " << m->shape() << " : " << m[ 1, 2 ] << "\n";

  // The list is only ever an rvalue source : it can be combined with other settings,
  // but it can never back a borrowed view (which would dangle on the temporary's backing array).
  // An explicit shape must literally match the list's overall shape (no reshaping).
  auto r = kwk::table(
      {
          {1, 2, 3},
          {4, 5, 6}
  },
      kwk::shape {2_c, 3_c});
  std::cout << "2D+shape    shape " << r->shape() << " : " << r[ 0, 1 ] << "\n";
}
