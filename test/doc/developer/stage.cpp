//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#include <kiwaku/kiwaku.hpp>
#include <cstddef>
#include <iostream>

using namespace kwk::literals;

struct snake_t
{
  template<kumi::concepts::product_type P, auto... S>
  static constexpr auto operator()(P const& p, kwk::shape<S...> const& sh) noexcept
  {
    auto const row     = static_cast<std::size_t>(get<0>(p));
    auto const column  = static_cast<std::size_t>(get<1>(p));
    auto const columns = static_cast<std::size_t>(get<1>(sh));
    return row * columns + (row % 2 == 0 ? column : columns - 1 - column);
  }
};

template<> inline constexpr bool kwk::is_traversal_v<snake_t>  = true;
template<> inline constexpr bool kwk::is_parametric_v<snake_t> = true;

int                              main()
{
  int  data[ 6 ] = {0, 1, 2, 3, 4, 5};
  auto t = kwk::table(kwk::source = data, kwk::shape {2_c, 3_c}, kwk::traversal = snake_t {});

  for(int i = 0; i < 2; ++i)
  {
    for(int j = 0; j < 3; ++j) std::cout << t[ i, j ] << " ";
    std::cout << "\n";
  }
}
