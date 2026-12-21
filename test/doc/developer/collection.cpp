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
  int  data[ 6 ] = {0, 1, 2, 3, 4, 5};
  auto t         = kwk::table(kwk::source = data, kwk::shape {2_c, 3_c});

  auto column    = t[ kwk::_, 1 ];
  auto row       = t[ 1 ];
  auto clone     = t;

  column[ 0, 0 ] = 10;
  row[ 2 ]       = 50;
  clone[ 0, 0 ]  = 99;

  std::cout << "t      ";
  for(auto i: t->indexes(0))
    for(auto j: t->indexes(1)) std::cout << t[ i, j ] << " ";
  std::cout << "\n";

  std::cout << "column " << column[ 0, 0 ] << " " << column[ 1, 0 ] << "\n";
  std::cout << "row    " << row[ 0 ] << " " << row[ 1 ] << " " << row[ 2 ] << "\n";
  std::cout << "clone  " << clone[ 0, 0 ] << " " << clone[ 0, 1 ] << " " << clone[ 1, 2 ] << "\n";
  std::cout << "data   " << data[ 1 ] << " " << data[ 5 ] << "\n";
  std::cout << "bytes  " << sizeof(t) << " " << sizeof(column) << " " << sizeof(row) << " "
            << sizeof(clone) << "\n";
}
