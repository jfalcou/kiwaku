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
  float ref[ 5 ] = {10.f, 20.f, 30.f, 40.f, 50.f};

  // The default c_index is the 0-based identity : logical == physical.
  auto  vc       = kwk::view(kwk::source = ref, kwk::shape {5_c});
  std::cout << "c_index vc[0] -> " << vc[ 0 ] << ", vc[4] -> " << vc[ 4 ] << "\n";

  // fortran_index shifts the origin to 1 : logical 1..5 address elements 0..4.
  auto vf = kwk::view(kwk::source = ref, kwk::shape {5_c}, kwk::fortran_index);
  std::cout << "fortran vf[1] -> " << vf[ 1 ] << ", vf[5] -> " << vf[ 5 ] << "\n";

  // An arbitrary origin via base_index = kumi::index<N> : logical k maps to physical k-N.
  auto vb = kwk::view(kwk::source = ref, kwk::shape {5_c}, kwk::base_index = kumi::index<2>);
  std::cout << "base=2 vb[2] -> " << vb[ 2 ] << ", vb[4] -> " << vb[ 4 ] << "\n";

  // A boundary wraps the physical index after the base shift.
  float d4[ 4 ] = {10.f, 20.f, 30.f, 40.f};
  auto  vft     = kwk::view(kwk::source = d4, kwk::shape {4_c}, kwk::fortran_index, kwk::wrap);
  std::cout << "wrap+fortran vft[5] -> " << vft[ 5 ] << "\n"; // logical 5 -> physical 4 -> wrap 0
}
