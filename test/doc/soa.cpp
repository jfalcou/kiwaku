//======================================================================================================================
/**
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
**/
//======================================================================================================================
#include <kiwaku/kiwaku.hpp>
#include <iostream>
#include <array>

using namespace kwk::literals;

int main()
{
  // A *struct-of-arrays* (SoA) collection stores a product kind : one contiguous fiber per field.
  // The kind `kumi::tuple<float, double>` is set with `kwk::as<K>()`, and the source is a kumi
  // tuple of per-field pointers (one over each field's data).
  using K                  = kumi::tuple<float, double>;

  std::array<float, 4>  xs = {1.f, 2.f, 3.f, 4.f};
  std::array<double, 4> ys = {10., 20., 30., 40.};

  auto                  s =
      kwk::table(kwk::source = kumi::tuple {xs.data(), ys.data()}, kwk::shape {4_c}, kwk::as<K>());

  std::cout << "soa size " << s->size() << "  kind " << s->kind() << "\n";

  // Each field is reached through `kwk::get<I>` : a scalar collection over that fiber.
  auto fx = kwk::get<0>(s);
  auto fy = kwk::get<1>(s);
  std::cout << "x[2] = " << fx[ 2 ] << "   y[3] = " << fy[ 3 ] << "\n";

  // Writes through a field view reach the owning region.
  fx[ 2 ] = 33.f;
  std::cout << "x[2] after write = " << fx[ 2 ] << "\n";
}
