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
  auto shape  = kwk::shape {3_c, 4_c};
  auto stride = kwk::to_stride(shape, kwk::order::row_major);
  auto chain  = kwk::floor | kwk::clamp | kwk::affine;

  std::cout << "coordinates " << chain.locate(kumi::tuple {1.7, 9.2}, shape) << "\n";
  std::cout << "slot        " << chain.resolve(kumi::tuple {1.7, 9.2}, shape, stride) << "\n";

  float data[ 4 ] = {10.f, 20.f, 30.f, 40.f};
  auto  t         = kwk::table(kwk::source = data, kwk::shape {4_c}, kwk::fortran_index, kwk::wrap);

  std::cout << "t[1] = " << t[ 1 ] << "\n";
  std::cout << "t[5] = " << t[ 5 ] << "\n";
  std::cout << "indices ";
  for(auto i: t->indexes(0)) std::cout << i << " ";
  std::cout << "\n";
}
