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
  // An indexable collection addresses values by position (an index tuple over a grid).
  std::array<float, 6> grid = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto                 idx  = kwk::table(kwk::source = grid, kwk::shape {2_c, 3_c});
  static_assert(kwk::concepts::collection<decltype(idx)>);
  static_assert(kwk::concepts::indexable_collection<decltype(idx)>);
  static_assert(kwk::concepts::relational_collection<decltype(idx)>);
  static_assert(!kwk::concepts::associative_collection<decltype(idx)>);

  // An associative collection addresses values by key through a finder (see the associative
  // example) instead of by position.
  std::array<char, 4>  keys  = {'a', 'b', 'c', 'd'};
  std::array<float, 4> vals  = {10.f, 20.f, 30.f, 40.f};
  auto                 assoc = kwk::table(kwk::source   = vals,
                                          kwk::of_shape = kwk::shape {4_c},
                                          kwk::finder   = kwk::associative(keys, std::size_t {3}));
  static_assert(kwk::concepts::collection<decltype(assoc)>);
  static_assert(kwk::concepts::associative_collection<decltype(assoc)>);
  static_assert(!kwk::concepts::indexable_collection<decltype(assoc)>);

  std::cout << "indexable   : " << idx[ 1, 2 ] << "\n";
  std::cout << "associative size : " << assoc->size() << "\n";
}
