//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - an AoS view of an array of records requires records

#include <kiwaku/kiwaku.hpp>
#include <cstddef>
#include <tuple>
#include <type_traits>

struct account
{
  double balance;
  int    number;
  long   secret[ 2 ];
};

template<std::size_t I> constexpr auto const& get(account const& a) noexcept
{
  if constexpr(I == 0) return a.balance;
  else return a.number;
}

template<> struct std::tuple_size<account> : std::integral_constant<std::size_t, 2>
{
};

template<> struct std::tuple_element<0, account>
{
  using type = double;
};

template<> struct std::tuple_element<1, account>
{
  using type = int;
};

using namespace kwk::literals;

int main()
{
  account const accounts[ 2 ] {};
  auto          v = kwk::view(kwk::source        = &accounts[ 0 ],
                              kwk::of_shape      = kwk::shape {2_c},
                              kwk::storage_order = kwk::order::aos);
}
