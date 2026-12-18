//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#include <kiwaku/kiwaku.hpp>
#include <array>
#include <cstddef>
#include <iostream>

using namespace kwk::literals;

int main()
{
  using record_t =
      kumi::record<kumi::field<kumi::name<"f">, float>, kumi::field<kumi::name<"d">, double>>;

  std::array<float, 8>  fs = {0.f, 1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f};
  std::array<double, 8> ds = {0., 10., 20., 30., 40., 50., 60., 70.};

  auto                  t  = kwk::table(
      kwk::source = kumi::tuple {fs.data(), ds.data()}, kwk::shape {2_c, 4_c}, kwk::as<record_t>());

  std::cout << "origins " << t->topology().offset<0>() << " " << t->topology().offset<1>() << "\n";

  auto f       = kwk::get<0>(t);
  auto d       = kwk::get<1>(t);
  auto byte_of = [ & ](auto const& x)
  { return reinterpret_cast<std::byte const*>(&x) - t->storage().data(); };

  std::cout << "f[1, 2] = " << f[ 1, 2 ] << " at byte " << byte_of(f[ 1, 2 ]) << "\n";
  std::cout << "d[1, 2] = " << d[ 1, 2 ] << " at byte " << byte_of(d[ 1, 2 ]) << "\n";

  d[ 1, 2 ] = 99.;
  std::cout << "d of t[1, 2] = " << kumi::get<kumi::name<"d"> {}>(t[ 1, 2 ]) << "\n";

  kumi::get<kumi::name<"d"> {}>(t[ 0, 3 ]) = -1.;
  std::cout << "d[0, 3] = " << d[ 0, 3 ] << "\n";
}
