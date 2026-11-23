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
  // The `kind` setting pins the storage element type. When it is absent the builder derives the
  // type from the source / generator; when present it overrides the default (real64) or shapes an
  // explicit type.

  // `as<T>()` builds an explicit kind from any type.
  auto a = kwk::table(kwk::source = std::array<int, 4> {1, 2, 3, 4}, kwk::as<int>());
  std::cout << "as<int>  : kind " << a->kind() << " -> " << a[ 2 ] << "\n";

  // Predefined kind presets for the common arithmetic types.
  auto r = kwk::table(kwk::shape {4_c}, kwk::real32);
  std::cout << "real32   : kind " << r->kind() << "  sizeof " << sizeof(r[ 0 ]) << "\n";

  auto i = kwk::table(kwk::shape {4_c}, kwk::int16);
  std::cout << "int16    : kind " << i->kind() << "  sizeof " << sizeof(i[ 0 ]) << "\n";

  // Product kinds (structs-of-arrays) are set with kwk::as<K>() too. The source is a kumi tuple of
  // per-field pointers, and `kind()` reports the whole product type.
  using K                  = kumi::tuple<float, double>;
  std::array<float, 3>  xs = {1.f, 2.f, 3.f};
  std::array<double, 3> ys = {10., 20., 30.};
  auto                  s =
      kwk::table(kwk::source = kumi::tuple {xs.data(), ys.data()}, kwk::shape {3_c}, kwk::as<K>());
  std::cout << "product  : kind " << s->kind() << "  size " << s->size() << "\n";
}
