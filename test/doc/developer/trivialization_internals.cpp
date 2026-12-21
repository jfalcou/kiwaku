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

void alignment_of_a_field()
{
  //! [align_up]
  using record = kumi::tuple<char, int, double>;

  static_assert(kwk::__::align_up(sizeof(char), alignof(int)) == 4);
  static_assert(kwk::__::align_up(4 + sizeof(int), alignof(double)) == 8);
  static_assert(kwk::__::align_up(8 + sizeof(double), alignof(record)) == sizeof(record));
  static_assert(kwk::__::align_up(13, 8) == 16);
  //! [align_up]
}

void fields_of_a_block()
{
  //! [aligned_prefix]
  using record = kumi::tuple<char, int, double>;
  auto order   = kwk::order::aosoa;
  auto t       = kwk::table(kwk::shape {2_c, 4_c}, kwk::as<record>(), kwk::storage_order = order);

  static_assert(kwk::__::aligned_prefix<record, 0>(4) == 0);
  static_assert(kwk::__::aligned_prefix<record, 1>(4) == 4);
  static_assert(kwk::__::aligned_prefix<record, 2>(4) == 24);
  static_assert(kwk::__::aligned_prefix<record, 3>(4) == 56);
  static_assert(t->topology().offset<2>() == 24);
  //! [aligned_prefix]
}

void nesting_of_a_leaf()
{
  //! [depth]
  using flat   = kumi::tuple<char, int, double>;
  using nested = kumi::tuple<char, kumi::tuple<int, double>>;
  using deep   = kumi::tuple<char, kumi::tuple<int, kumi::tuple<short, double>>>;

  static_assert(kwk::__::depth<flat, 2>::value == 0);
  static_assert(kwk::__::depth<nested, 0>::value == 1);
  static_assert(kwk::__::depth<nested, 2>::value == 1);
  static_assert(kwk::__::depth<deep, 0>::value == 1);
  static_assert(kwk::__::depth<deep, 3>::value == 2);
  //! [depth]

  //! [depth_v]
  using record = kumi::tuple<char, kumi::tuple<int, double>>;
  auto t       = kwk::table(
      kwk::shape {
          3_c, kwk::shape {2_c, kwk::shape {2_c}}
  },
      kwk::as<record>());

  static_assert(kumi::size_v<decltype(t->region().levels())> == 2);
  static_assert(kwk::__::depth_v<record, 0> == 1);
  static_assert(kwk::__::depth_v<record, 1> == 1);
  static_assert(kwk::__::depth_v<kumi::tuple<char, int, double>, 1> == 0);
  //! [depth_v]
}

void record_of_a_level()
{
  //! [descent_at]
  using inner  = kumi::tuple<int, double>;
  using nested = kumi::tuple<char, inner>;

  static_assert(std::same_as<kwk::__::descent_at<nested, 2, 1, 1>::type, nested>);
  static_assert(kwk::__::descent_at<nested, 2, 1, 1>::leaf == 2);
  static_assert(std::same_as<kwk::__::descent_at<nested, 2, 0, 1>::type, inner>);
  static_assert(kwk::__::descent_at<nested, 2, 0, 1>::leaf == 1);
  static_assert(std::same_as<kwk::__::descent_at<nested, 0, 0, 1>::type, char>);
  //! [descent_at]
}

void pacing_of_a_region()
{
  //! [pacing_v]
  using flat   = kumi::tuple<char, int, double>;
  using nested = kumi::tuple<char, kumi::tuple<int, double>>;
  auto plain   = kwk::shape {2_c, 4_c};
  auto tiled   = kwk::shape {
      3_c, kwk::shape {2_c, kwk::shape {2_c}}
  };

  static_assert(kwk::__::pacing_v<nested, kwk::soa, decltype(tiled)>);
  static_assert(!kwk::__::pacing_v<nested, kwk::aos, decltype(tiled)>);
  static_assert(!kwk::__::pacing_v<nested, kwk::soa, decltype(plain)>);
  static_assert(!kwk::__::pacing_v<flat, kwk::soa, decltype(tiled)>);
  //! [pacing_v]
}

void boundary_of_a_block()
{
  //! [block_boundary]
  using record = kumi::tuple<char, int, double>;
  using flat   = std::array<std::size_t, 2>;
  auto order   = kwk::order::aosoa;
  auto t       = kwk::table(kwk::shape {2_c, 4_c}, kwk::as<record>(), kwk::storage_order = order);

  static_assert(kwk::__::block_boundary(flat {2, 4}, flat {4, 1}, 4) == 4);
  static_assert(get<0>(t->region().levels()) == 4);
  static_assert(kwk::__::block_boundary(flat {2, 4}, flat {5, 1}, 4) == 5);
  static_assert(kwk::__::block_boundary(flat {2, 4}, flat {1, 2}, 4) == 0);
  //! [block_boundary]
}

void level_of_a_region()
{
  //! [make_level]
  using record = kumi::tuple<char, int, double>;
  auto fixed   = kwk::shape {2, 4_c};
  auto loose   = kwk::shape {2, 4};
  auto known   = kwk::__::make_level<record, kwk::aosoa, 0>(fixed, kwk::stride {4_c, 1_c});
  auto stored  = kwk::__::make_level<record, kwk::aosoa, 0>(loose, kwk::stride {4, 1});

  static_assert(std::same_as<decltype(known), kwk::constant<std::size_t {4}>>);
  static_assert(std::same_as<decltype(stored), kwk::config::size_type>);
  expect(stored == 4);
  //! [make_level]
}

void levels_of_a_region()
{
  //! [make_levels]
  using record = kumi::tuple<char, int, double>;
  auto dims    = kwk::shape {2_c, 4_c};
  auto t       = kwk::table(dims, kwk::as<record>(), kwk::storage_order = kwk::order::aosoa);
  auto levels  = kwk::__::make_levels<record, kwk::aosoa>(dims, t->stride());
  auto none    = kwk::__::make_levels<record, kwk::soa>(dims, t->stride());

  static_assert(std::same_as<decltype(levels), decltype(t->region().levels())>);
  static_assert(get<0>(levels) == 4);
  static_assert(kumi::size_v<decltype(none)> == 0);
  //! [make_levels]
}

void window_over_blocks()
{
  //! [keeps_levels]
  using record = kumi::tuple<char, int, double>;
  auto order   = kwk::order::aosoa;
  auto t       = kwk::table(kwk::shape {2_c, 4_c}, kwk::as<record>(), kwk::storage_order = order);
  auto levels  = t->region().levels();
  auto columns = kwk::shape {2_c, 2_c};

  static_assert(kwk::__::keeps_levels(levels, columns, t->stride(), 1));
  static_assert(!kwk::__::keeps_levels(levels, columns, t->stride(), 3));
  //! [keeps_levels]
}

void bytes_of_a_block()
{
  //! [unit]
  using inner  = kumi::tuple<int, double>;
  using nested = kumi::tuple<char, inner>;
  auto t       = kwk::table(
      kwk::shape {
          3_c, kwk::shape {2_c, kwk::shape {2_c}}
  },
      kwk::as<nested>());
  auto levels = t->region().levels();

  static_assert(kwk::__::unit<char, 0>(levels) == 2);
  static_assert(kwk::__::unit<inner, 0>(levels) == 24);
  static_assert(kwk::__::unit<nested, 1>(levels) == 56);
  //! [unit]
}

void levels_of_one_record()
{
  //! [one_record]
  using record = kumi::tuple<char, int, double>;
  using nested = kumi::tuple<char, kumi::tuple<int, double>>;

  static_assert(kumi::size_v<kwk::__::one_record> == 2);
  static_assert(kwk::__::unit<record, 0>(kwk::__::one_record {}) == sizeof(record));
  static_assert(kwk::__::unit<nested, 0>(kwk::__::one_record {}) == sizeof(nested));
  static_assert(kwk::__::unit<nested, 1>(kwk::__::one_record {}) == sizeof(nested));
  //! [one_record]
}

void bytes_of_a_run()
{
  //! [region]
  using inner  = kumi::tuple<int, double>;
  using nested = kumi::tuple<char, inner>;
  auto t       = kwk::table(
      kwk::shape {
          3_c, kwk::shape {2_c, kwk::shape {2_c}}
  },
      kwk::as<nested>());
  auto levels = t->region().levels();

  static_assert(kwk::__::region<inner, 0>(4, levels) == 48);
  static_assert(kwk::__::region<inner, 0>(3, levels) == 48);
  static_assert(kwk::__::region<nested, 1>(12, levels) == 168);
  //! [region]
}

void fields_of_a_nested_block()
{
  //! [elements_prefix]
  using nested = kumi::tuple<char, kumi::tuple<int, double>>;
  auto t       = kwk::table(
      kwk::shape {
          3_c, kwk::shape {2_c, kwk::shape {2_c}}
  },
      kwk::as<nested>());
  auto levels = t->region().levels();

  static_assert(kwk::__::elements_prefix<nested, 1, 0>(levels) == 0);
  static_assert(kwk::__::elements_prefix<nested, 1, 1>(levels) == 4);
  static_assert(kwk::__::elements_prefix<nested, 1, 2>(levels) == 56);
  static_assert(t->topology().offset<1>() == 8);
  //! [elements_prefix]
}

void origin_of_a_leaf()
{
  //! [origin]
  using record = kumi::tuple<char, int, double>;
  auto dims    = kwk::shape {2_c, 4_c};
  auto soa     = kwk::table(dims, kwk::as<record>());
  auto aosoa   = kwk::table(dims, kwk::as<record>(), kwk::storage_order = kwk::order::aosoa);

  static_assert(kwk::__::origin<record, 2>(soa->region().levels(), 8) == 40);
  static_assert(kwk::__::origin<record, 2>(aosoa->region().levels(), 8) == 24);
  expect(soa->topology().offset<2>() == 40);
  static_assert(aosoa->topology().offset<2>() == 24);
  //! [origin]
}

void step_of_a_leaf()
{
  //! [step_slot]
  using record = kumi::tuple<char, int, double>;
  auto order   = kwk::order::aosoa;
  auto t       = kwk::table(kwk::shape {2_c, 4_c}, kwk::as<record>(), kwk::storage_order = order);
  auto levels  = t->region().levels();

  static_assert(kwk::__::step<record, 1>(levels, 3) == 12);
  static_assert(kwk::__::step<record, 1>(levels, 4) == 56);
  static_assert(kwk::__::step<record, 1>(levels, 6) == 64);
  static_assert(kwk::__::step<record, 2>(levels, 6) == 72);
  //! [step_slot]
}

void step_to_a_position()
{
  //! [step_position]
  using record = kumi::tuple<char, int, double>;
  auto order   = kwk::order::aosoa;
  auto t       = kwk::table(kwk::shape {2_c, 4_c}, kwk::as<record>(), kwk::storage_order = order);
  auto levels  = t->region().levels();

  constexpr auto pos = kumi::tuple {1, 2};

  static_assert(t->stride() == kwk::stride {4_c, 1_c});
  static_assert(kwk::__::step<record, 1>(levels, pos, t->stride()) == 1 * 56 + 2 * 4);
  static_assert(kwk::__::step<record, 2>(levels, pos, t->stride()) == 1 * 56 + 2 * 8);
  static_assert(kwk::__::step<record, 2>(levels, 6) == 72);
  //! [step_position]
}

void slot_of_a_byte()
{
  //! [slot_at]
  using record = kumi::tuple<char, int, double>;
  auto order   = kwk::order::aosoa;
  auto t       = kwk::table(kwk::shape {2_c, 4_c}, kwk::as<record>(), kwk::storage_order = order);
  auto row     = t[ kwk::slicer {1, 2, 1}, kwk::slicer {0, 4, 1} ];
  auto levels  = t->region().levels();

  static_assert(kwk::__::step<record, 0>(levels, 6) == 58);
  static_assert(kwk::__::slot_at<record>(levels, 58) == 6);
  expect(kwk::__::slot_at<record>(levels, row->topology().offset<0>()) == 4);
  //! [slot_at]
}

void stride_of_a_field_view()
{
  //! [projected_stride]
  using record = kumi::tuple<char, int, double>;
  auto order   = kwk::order::aosoa;
  auto t       = kwk::table(kwk::shape {2_c, 4_c}, kwk::as<record>(), kwk::storage_order = order);
  auto levels  = t->region().levels();
  auto ints    = kwk::get<1>(t);

  auto steps   = kwk::__::projected_stride<record, 1>(levels, t->shape(), t->stride(), order);
  static_assert(steps == kwk::stride {14_c, 1_c});
  static_assert(std::same_as<decltype(steps), std::remove_cvref_t<decltype(ints->stride())>>);
  //! [projected_stride]
}

void bytes_of_a_region()
{
  //! [region_bytes]
  using record = kumi::tuple<char, int, double>;
  auto dims    = kwk::shape {2_c, 4_c};
  auto soa     = kwk::table(dims, kwk::as<record>());
  auto aos     = kwk::table(dims, kwk::as<record>(), kwk::storage_order = kwk::order::aos);
  auto aosoa   = kwk::table(dims, kwk::as<record>(), kwk::storage_order = kwk::order::aosoa);

  static_assert(kwk::__::region_bytes<record>(soa->region().levels(), 8) == 104);
  static_assert(kwk::__::region_bytes<record>(aos->region().levels(), 8) == 128);
  static_assert(kwk::__::region_bytes<record>(aosoa->region().levels(), 8) == 112);
  //! [region_bytes]
}

int main()
{
  alignment_of_a_field();
  fields_of_a_block();
  nesting_of_a_leaf();
  record_of_a_level();
  pacing_of_a_region();
  boundary_of_a_block();
  level_of_a_region();
  levels_of_a_region();
  window_over_blocks();
  bytes_of_a_block();
  levels_of_one_record();
  bytes_of_a_run();
  fields_of_a_nested_block();
  origin_of_a_leaf();
  step_of_a_leaf();
  step_to_a_position();
  slot_of_a_byte();
  stride_of_a_field_view();
  bytes_of_a_region();
  std::cout << "trivialization internals checked\n";
}
