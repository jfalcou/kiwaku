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
#include <type_traits>

using namespace kwk::literals;

int main()
{
  using record_t = kumi::tuple<float, double>;

  auto t         = kwk::table(kwk::of_shape = kwk::shape {2_c, 4_c},
                              kwk::as<record_t>(),
                              kwk::storage_order = kwk::order::aosoa);
  auto v         = t[ kwk::slicer {0, 2, 1}, kwk::slicer {1, 3, 1} ];

  auto byte_of   = [ & ](auto const& x)
  { return reinterpret_cast<std::byte const*>(&x) - t->storage().data(); };
  auto bytes = [ & ](char const* name, auto& c)
  {
    auto const length = static_cast<std::size_t>(get<0>(c->region().levels()));
    std::cout << name << ", blocks of " << length << "\n";
    for(int i = 0; i < 2; ++i)
      for(int j = 0; j < 2; ++j)
        std::cout << "  [" << i << ", " << j << "] f at byte " << byte_of(kumi::get<0>(c[ i, j ]))
                  << ", d at byte " << byte_of(kumi::get<1>(c[ i, j ])) << "\n";
  };

  bytes("table", t);
  bytes("view of columns 1 and 2", v);

  std::array<int, 16> values {};
  auto m = kwk::table(kwk::source = values, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);
  auto s = m[ kwk::slicer {2, 4, 1}, kwk::slicer {1, 3, 1} ];
  auto c = m[ kwk::slicer {2_c, 4_c, 1_c}, kwk::slicer {1_c, 3_c, 1_c} ];

  std::cout << "slice of rows 2 to 3 and columns 1 to 2 of a Morton table\n";
  for(int i = 0; i < 2; ++i)
    for(int j = 0; j < 2; ++j)
    {
      auto const g = s->placement().global(kumi::tuple {i, j});
      std::cout << "  [" << i << ", " << j << "] is [" << kumi::get<0>(g) << ", " << kumi::get<1>(g)
                << "] of the table, at slot " << (&s[ i, j ] - &m[ 0, 0 ]) << "\n";
    }

  std::cout << std::boolalpha;
  std::cout << "placement by run-time values " << sizeof(s->placement()) << " bytes\n";
  std::cout << "placement by constants empty "
            << std::is_empty_v<std::remove_cvref_t<decltype(c->placement())>> << "\n";
}
