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
  // A continuous collection accepts fractional positions : the quantizer setting sits at the
  // front of the accessor chain and snaps each real leaf back onto the lattice before the
  // boundary and the sink see it.
  float data[ 9 ] = {1, 2, 3, 4, 5, 6, 7, 8, 9};

  auto  f = kwk::view(kwk::source = data, kwk::shape {3_c, 3_c}, kwk::continuous = kwk::floor);
  std::cout << "floor   f[1.9, 0.1] = " << f[ 1.9, 0.1 ] << "\n"; // (1, 0) -> 4
  std::cout << "floor   f[2.9, 2.9] = " << f[ 2.9, 2.9 ] << "\n"; // (2, 2) -> 9

  auto c = kwk::view(kwk::source = data, kwk::shape {3_c, 3_c}, kwk::continuous = kwk::ceil);
  std::cout << "ceil    c[1.1, 0.0] = " << c[ 1.1, 0.0 ] << "\n"; // (2, 0) -> 7
  std::cout << "ceil    c[0.1, 1.9] = " << c[ 0.1, 1.9 ] << "\n"; // (1, 2) -> 6

  auto r = kwk::view(kwk::source = data, kwk::shape {3_c, 3_c}, kwk::continuous = kwk::round);
  std::cout << "round   r[0.4, 0.0] = " << r[ 0.4, 0.0 ] << "\n"; // (0, 0) -> 1
  std::cout << "round   r[0.5, 0.0] = " << r[ 0.5, 0.0 ]
            << "\n"; // ties away from zero : (1, 0) -> 4

  auto n = kwk::view(kwk::source = data, kwk::shape {3_c, 3_c}, kwk::continuous = kwk::nearest);
  std::cout << "nearest n[0.5, 0.0] = " << n[ 0.5, 0.0 ] << "\n"; // ties to even : (0, 0) -> 1
  std::cout << "nearest n[1.5, 0.0] = " << n[ 1.5, 0.0 ] << "\n"; // ties to even : (2, 0) -> 7

  // Integral taps flow through untouched, on a continuous or a finite collection alike.
  std::cout << "integral f[2, 1]    = " << f[ 2, 1 ] << "\n"; // 8
}
