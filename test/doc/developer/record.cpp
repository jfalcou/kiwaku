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
  using pair_t  = kumi::tuple<int, int>;
  using pairs_t = kumi::tuple<pair_t, pair_t>;
  auto pairs    = kwk::table(kwk::of_shape = kwk::shape<kwk::shape(2_c, kwk::shape(2_c))> {},
                             kwk::as<pairs_t>());

  static_assert(get<0>(pairs->region().levels()) == 2 && get<1>(pairs->region().levels()) == 4);
  static_assert(pairs->topology().offset<2>() == 32 && pairs->topology().offset<3>() == 40);

  using vec_t = kumi::tuple<float, double>;
  using tagged_t =
      kumi::record<kumi::field<kumi::name<"vec">, vec_t>, kumi::field<kumi::name<"tag">, int>>;
  auto tiles = kwk::table(kwk::of_shape =
                              kwk::shape {
                                  2_c, 3_c, kwk::shape {2_c, 2_c, kwk::shape {2_c, 2_c}}
  },
                          kwk::as<tagged_t>());

  static_assert(kumi::size_v<decltype(tiles->region().levels())> == 2);
  static_assert(get<0>(tiles->region().levels()) == 4 && get<1>(tiles->region().levels()) == 16);
  static_assert(tiles->topology().offset<1>() == 16 && tiles->topology().offset<2>() == 192);
  using order_t = decltype(kwk::order::row_major);
  static_assert(kwk::region_bytes<tagged_t, order_t>(tiles->shape(), tiles->stride()) == 1536);

  using wrapped_t = kwk::shape<kwk::shape(2_c, 3_c, kwk::shape(2_c, 2_c, kwk::shape(2_c, 2_c)))>;
  auto wrapped    = kwk::table(kwk::of_shape = wrapped_t {}, kwk::as<tagged_t>());

  static_assert(kumi::size_v<decltype(wrapped->region().levels())> == 3);
  static_assert(get<2>(wrapped->region().levels()) == 96);
  static_assert(wrapped->topology().offset<1>() == 64 && wrapped->topology().offset<2>() == 1152);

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
