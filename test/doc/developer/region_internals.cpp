//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#include <kiwaku/kiwaku.hpp>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <type_traits>

using namespace kwk::literals;

void expect(bool condition)
{
  if(!condition) std::exit(1);
}

void block_levels_of_a_shape()
{
  //! [block_levels]
  constexpr auto matrix = kwk::shape {2_c, 4_c};
  constexpr auto outer  = kwk::shape {
      kwk::shape {2_c, 2_c},
       3_c
  };
  constexpr auto inner = kwk::shape {
      2_c, kwk::shape {3_c, 4_c}
  };

  static_assert(kwk::__::block_levels(matrix) == kumi::tuple {4u, 8u});
  static_assert(kwk::__::block_levels(outer) == kumi::tuple {3u, 6u, 12u});
  static_assert(kwk::__::block_levels(inner) == kumi::tuple {12u, 24u});
  //! [block_levels]
}

void levels_of_a_region()
{
  //! [level_storage]
  using record  = kumi::tuple<float, double>;
  auto fixed    = kwk::table(kwk::shape {2_c, 4_c}, kwk::as<record>(), kwk::order::aosoa);
  auto sized    = kwk::table(kwk::shape {2, 4}, kwk::as<record>(), kwk::order::aosoa);
  using fixed_t = std::remove_cvref_t<decltype(fixed->region())>::levels_type;
  using sized_t = std::remove_cvref_t<decltype(sized->region())>::levels_type;

  static_assert(std::is_empty_v<kwk::__::level_storage<fixed_t>>);
  static_assert(sizeof(kwk::__::level_storage<sized_t>) == sizeof(kwk::config::size_type));
  expect(get<0>(sized->region().levels()) == 4);
  //! [level_storage]
}

void extents_of_a_region()
{
  //! [extent_storage]
  std::array<int, 16> data {};
  auto m          = kwk::table(kwk::source = data, kwk::shape {4, 4}, kwk::traversal = kwk::morton);
  auto s          = m[ kwk::slicer {2, 4, 1}, kwk::slicer {1, 3, 1} ];
  using extents_t = std::remove_cvref_t<decltype(s->region())>::extents_type;

  static_assert(sizeof(kwk::__::extent_storage<extents_t>) == sizeof(extents_t));
  static_assert(std::is_empty_v<kwk::__::extent_storage<decltype(kwk::shape {4_c, 4_c})>>);
  expect(s->region().extents() == m->shape());
  //! [extent_storage]
}

void region_of_a_collection()
{
  //! [region_t]
  using record = kumi::tuple<float, double>;
  auto t       = kwk::table(kwk::shape {2_c, 4_c}, kwk::as<record>(), kwk::order::aosoa);
  auto v       = t[ kwk::slicer {0, 2, 1}, kwk::slicer {1, 3, 1} ];

  static_assert(std::same_as<decltype(v->region()), decltype(t->region())>);
  static_assert(get<0>(t->region().levels()) == 4);
  static_assert(t->region().step<record, 0>(std::size_t {6}) == 56);
  static_assert(t->region().step<record, 1>(std::size_t {6}) == 64);
  //! [region_t]
}

void linearity_of_a_region()
{
  //! [linear_v]
  using record = kumi::tuple<float, double>;
  auto soa     = kwk::table(kwk::shape {2_c, 4_c}, kwk::as<record>(), kwk::order::soa);
  auto aos     = kwk::table(kwk::shape {2_c, 4_c}, kwk::as<record>(), kwk::order::aos);
  auto aosoa   = kwk::table(kwk::shape {2_c, 4_c}, kwk::as<record>(), kwk::order::aosoa);

  static_assert(kwk::__::linear_v<std::remove_cvref_t<decltype(soa->region())>>);
  static_assert(kwk::__::linear_v<std::remove_cvref_t<decltype(aos->region())>>);
  static_assert(!kwk::__::linear_v<std::remove_cvref_t<decltype(aosoa->region())>>);
  static_assert(kwk::__::linear_v<kwk::storage_of_t<decltype(aosoa)>>);
  //! [linear_v]
}

void linearity_of_a_collection()
{
  //! [linear_region_v]
  using record = kumi::tuple<float, double>;
  auto scalars = kwk::table(kwk::shape {2_c, 4_c}, kwk::as<float>());
  auto aos     = kwk::table(kwk::shape {2_c, 4_c}, kwk::as<record>(), kwk::order::aos);
  auto aosoa   = kwk::table(kwk::shape {2_c, 4_c}, kwk::as<record>(), kwk::order::aosoa);

  static_assert(kwk::__::linear_region_v<decltype(scalars)>);
  static_assert(kwk::__::linear_region_v<decltype(aos)>);
  static_assert(!kwk::__::linear_region_v<decltype(aosoa)>);
  //! [linear_region_v]
}

void coordinate_of_a_slice()
{
  //! [as_coordinate]
  std::array<int, 16> data {};
  auto m = kwk::table(kwk::source = data, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);
  auto s = m[ kwk::slicer {2_c, 4_c, 1_c}, kwk::slicer {1, 3, 1} ];

  static_assert(std::is_empty_v<decltype(kwk::__::as_coordinate(2_c))>);
  static_assert(std::same_as<decltype(kwk::__::as_coordinate(1)), kwk::config::position_type>);
  static_assert(kwk::__::as_coordinate(2_c) == 2_c && s->placement().start<0>() == 2_c);
  expect(kwk::__::as_coordinate(1) == s->placement().start<1>());
  //! [as_coordinate]
}

void start_of_a_composed_placement()
{
  //! [coordinate_sum]
  std::array<int, 16> data {};
  auto m = kwk::table(kwk::source = data, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);
  auto v = m[ kwk::slicer {0_c, 4_c, 1_c}, kwk::slicer {1_c, 4_c, 1_c} ];
  auto s = v[ kwk::slicer {1_c, 4_c, 2_c}, kwk::slicer {1, 3, 1} ];

  static_assert(std::is_empty_v<decltype(kwk::__::coordinate_sum(0_c, 1_c))>);
  static_assert(kwk::__::coordinate_sum(0_c, 1_c) == 1_c && s->placement().start<0>() == 1_c);
  static_assert(kwk::__::coordinate_sum(1_c, 1) == 2);
  expect(s->placement().start<1>() == 2);
  //! [coordinate_sum]
}

void step_of_a_composed_placement()
{
  //! [coordinate_product]
  std::array<int, 16> data {};
  auto m = kwk::table(kwk::source = data, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);
  auto v = m[ kwk::slicer {0_c, 4_c, 1_c}, kwk::slicer {1_c, 4_c, 1_c} ];
  auto s = v[ kwk::slicer {1_c, 4_c, 2_c}, kwk::slicer {1, 3, 1} ];

  static_assert(std::is_empty_v<decltype(kwk::__::coordinate_product(1_c, 2_c))>);
  static_assert(kwk::__::coordinate_product(1_c, 2_c) == 2_c && s->placement().step<0>() == 2_c);
  static_assert(kwk::__::coordinate_product(1_c, 1) == 1);
  expect(s->placement().step<1>() == 1);
  //! [coordinate_product]
}

void placement_of_a_slice()
{
  //! [make_placement]
  std::array<int, 16> data {};
  auto m = kwk::table(kwk::source = data, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);
  auto s = m[ kwk::slicer {2_c, 4_c, 1_c}, kwk::slicer {1, 3, 1} ];
  auto p = kwk::__::make_placement(kumi::tuple {2_c, 1}, kumi::tuple {1_c, 1});

  static_assert(std::same_as<decltype(p), std::remove_cvref_t<decltype(s->placement())>>);
  static_assert(sizeof(p) == 2 * sizeof(kwk::config::position_type));
  expect(p.start<1>() == s->placement().start<1>() && p.step<1>() == s->placement().step<1>());
  //! [make_placement]
}

void positions_of_a_slice()
{
  //! [placement_t]
  std::array<int, 16> data {};
  auto m = kwk::table(kwk::source = data, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);
  auto s = m[ kwk::slicer {2, 4, 1}, kwk::slicer {1, 3, 1} ];
  auto c = m[ kwk::slicer {2_c, 4_c, 1_c}, kwk::slicer {1_c, 3_c, 1_c} ];

  static_assert(sizeof(s->placement()) == 4 * sizeof(kwk::config::position_type));
  static_assert(std::is_empty_v<std::remove_cvref_t<decltype(c->placement())>>);
  static_assert(c->placement().global(kumi::tuple {1, 0}) == kumi::tuple {3u, 1u});
  expect(&s[ 1, 0 ] == &m[ 3, 1 ] && &c[ 1, 0 ] == &m[ 3, 1 ]);
  //! [placement_t]
}

void identifier_of_a_region()
{
  //! [region_id]
  using record = kumi::tuple<float, double>;
  auto t       = kwk::table(kwk::shape {2, 4}, kwk::as<record>(), kwk::order::aosoa);
  auto option  = (kwk::__::region_id {} = t->region());
  using whole  = std::remove_cvref_t<decltype(t->region())>;

  static_assert(std::same_as<decltype(option), kumi::field<kwk::__::region_id, whole>>);
  static_assert(to_str(kwk::__::region_id {}) == kwk::str {"Region"});
  expect(get<0>(option.value.levels()) == 4);
  //! [region_id]
}

void identifier_of_a_placement()
{
  //! [placement_id]
  std::array<int, 16> data {};
  auto m      = kwk::table(kwk::source = data, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);
  auto s      = m[ kwk::slicer {2, 4, 1}, kwk::slicer {1, 3, 1} ];
  auto option = (kwk::__::placement_id {} = s->placement());
  using place = std::remove_cvref_t<decltype(s->placement())>;

  static_assert(std::same_as<decltype(option), kumi::field<kwk::__::placement_id, place>>);
  static_assert(to_str(kwk::__::placement_id {}) == kwk::str {"Placement"});
  expect(option.value.start<0>() == 2);
  //! [placement_id]
}

void region_named_by_an_option()
{
  //! [of_region]
  std::array<int, 16> data {};
  auto m     = kwk::table(kwk::source = data, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);
  auto dims  = kwk::shape {2, 2};
  auto whole = kwk::__::region_t {kwk::__::compressed_tuple<> {}, m->shape()};
  auto place = kwk::__::make_placement(kumi::tuple {2, 1}, kumi::tuple {1, 1});
  auto s     = kwk::view(kwk::source = m,
                         dims,
                         kwk::to_stride(dims, m->order()),
                         kwk::__::of_region = whole,
                         kwk::__::placed    = place);

  expect(s->region().extents() == m->shape() && &s[ 1, 0 ] == &m[ 3, 1 ]);
  //! [of_region]
}

void placement_named_by_an_option()
{
  //! [placed]
  std::array<int, 16> data {};
  auto m = kwk::table(kwk::source = data, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);
  auto s = m[ kwk::slicer {2, 4, 1}, kwk::slicer {0, 2, 1} ];
  auto p = kwk::__::make_placement(kumi::tuple {0, 2}, kumi::tuple {1, 1});
  auto v = kwk::view(kwk::source = s, kwk::__::placed = p);

  expect(&s[ 1, 0 ] == &m[ 3, 0 ]);
  expect(&v[ 1, 0 ] == &m[ 1, 2 ]);
  //! [placed]
}

int main()
{
  block_levels_of_a_shape();
  levels_of_a_region();
  extents_of_a_region();
  region_of_a_collection();
  linearity_of_a_region();
  linearity_of_a_collection();
  coordinate_of_a_slice();
  start_of_a_composed_placement();
  step_of_a_composed_placement();
  placement_of_a_slice();
  positions_of_a_slice();
  identifier_of_a_region();
  identifier_of_a_placement();
  region_named_by_an_option();
  placement_named_by_an_option();
  std::cout << "region internals checked\n";
}
