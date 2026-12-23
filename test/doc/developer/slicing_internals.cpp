//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#include <kiwaku/kiwaku.hpp>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <type_traits>

using namespace kwk::literals;

void expect(bool condition)
{
  if(!condition) std::exit(1);
}

//! [to_slicer]
namespace sampling
{
  struct odd_indices
  {
  };

  constexpr auto to_slicer(odd_indices) { return kwk::slicer {1, kwk::end, 2}; }
}

static_assert(kwk::to_slicer(sampling::odd_indices {}).start() == 1);
static_assert(kwk::slice_extent(8, kwk::to_slicer(sampling::odd_indices {})) == 4);
//! [to_slicer]

//! [customized]
namespace grid
{
  struct interior
  {
  };

  constexpr auto to_slicer(interior) { return kwk::between(1, kwk::end - 1); }
}

static_assert(kwk::__::slicing::customized<grid::interior>);
static_assert(kwk::slice_extent(6, kwk::to_slicer(grid::interior {})) == 4);
static_assert(!kwk::__::slicing::customized<int>);
//! [customized]

//! [is_nothrow_slicer_v]
namespace legacy
{
  struct stripes
  {
  };

  auto to_slicer(stripes) { return kwk::slicer {0, kwk::end, 4}; }
}

static_assert(kwk::__::is_nothrow_slicer_v<int>);
static_assert(!kwk::__::is_nothrow_slicer_v<legacy::stripes>);
static_assert(!noexcept(kwk::first(8)[ legacy::stripes {} ]));
//! [is_nothrow_slicer_v]

void classes_of_slicer()
{
  //! [is_slicer_v]
  auto range  = kwk::between(1, 5);
  auto nested = range[ kwk::every(2) ];

  static_assert(kwk::__::is_slicer_v<decltype(range)>);
  static_assert(kwk::__::is_slicer_v<decltype(nested)>);
  static_assert(kwk::__::is_slicer_v<kwk::__::index_slicer<int>>);
  static_assert(!kwk::__::is_slicer_v<int>);
  static_assert(!kwk::__::is_slicer_v<kwk::wildcard_t>);
  //! [is_slicer_v]
}

void conversion_to_a_slicer()
{
  //! [to_slicer_t]
  using kwk::__::slicing::to_slicer_t;
  constexpr auto index = kwk::to_slicer(2);

  static_assert(std::same_as<decltype(kwk::to_slicer), to_slicer_t const>);
  static_assert(index.start() == 2 && index.stop() == 3 && index.step() == 1);
  static_assert(std::is_nothrow_invocable_v<to_slicer_t, decltype(kwk::end - 1)>);
  static_assert(!std::is_invocable_v<to_slicer_t, float>);
  //! [to_slicer_t]
}

void indices_of_a_subscript()
{
  //! [is_index_v]
  float data[ 6 ] = {};
  auto  v         = kwk::view(kwk::source = data, kwk::shape {2_c, 3_c});

  static_assert(kwk::__::is_index_v<int>);
  static_assert(!kwk::__::is_index_v<kwk::wildcard_t>);
  static_assert(std::same_as<decltype(v[ 1, 2 ]), float&>);
  static_assert(kwk::concepts::collection<decltype(v[ 1, kwk::_ ])>);
  //! [is_index_v]
}

void indices_of_a_position()
{
  //! [is_index_position_v]
  auto t = kwk::table(kwk::shape {2_c, 3_c}, kwk::as<float>());

  static_assert(kwk::__::is_index_position_v<kumi::tuple<int, int>>);
  static_assert(!kwk::__::is_index_position_v<kumi::tuple<int, kwk::wildcard_t>>);
  static_assert(std::same_as<decltype(t[ kumi::tuple {1, 2} ]), float&>);
  static_assert(kwk::concepts::collection<decltype(t[ kumi::tuple {1, kwk::_} ])>);
  //! [is_index_position_v]
}

void bounds_of_a_slicer()
{
  //! [static_bound_v]
  auto fixed = kwk::slicer {2_c, kwk::end, 1_c};
  auto loose = kwk::slicer {2, kwk::end - 1, 1_c};

  static_assert(kwk::__::static_bound_v<decltype(fixed.start())>);
  static_assert(kwk::__::static_bound_v<decltype(fixed.stop())>);
  static_assert(!kwk::__::static_bound_v<decltype(loose.start())>);
  static_assert(!kwk::__::static_bound_v<decltype(loose.stop())>);
  static_assert(kwk::__::static_bound_v<kwk::wildcard_t>);
  //! [static_bound_v]

  //! [integral_bound_v]
  auto tail = kwk::slicer {2, kwk::end - 1, kwk::_};

  static_assert(kwk::__::integral_bound_v<decltype(tail.start())>);
  static_assert(kwk::__::integral_bound_v<decltype(tail.stop())>);
  static_assert(kwk::__::integral_bound_v<decltype(tail.step())>);
  static_assert(kwk::__::integral_bound_v<kwk::wildcard_t>);
  static_assert(!kwk::__::integral_bound_v<float>);
  //! [integral_bound_v]
}

void static_slicers()
{
  //! [static_slicer_v]
  auto even = kwk::slicer {0_c, kwk::end, 2_c};
  auto some = kwk::slicer {0, kwk::end, 2_c};

  static_assert(kwk::__::static_slicer_v<decltype(even)>);
  static_assert(!kwk::__::static_slicer_v<decltype(some)>);
  static_assert(decltype(kwk::slice_extent(6_c, even))::value == 3);
  static_assert(std::same_as<decltype(kwk::slice_extent(6_c, some)), kwk::config::size_type>);
  //! [static_slicer_v]

  //! [static_step_v]
  static_assert(kwk::__::static_step_v<decltype(kwk::first(3))>);
  static_assert(kwk::__::static_step_v<decltype(kwk::slicer {0, 6, 2_c})>);
  static_assert(!kwk::__::static_step_v<decltype(kwk::every(2))>);
  static_assert(!kwk::__::static_step_v<decltype(kwk::first(3)[ kwk::every(2) ])>);
  static_assert(kwk::__::static_step_v<kwk::__::index_slicer<int>>);
  //! [static_step_v]
}

void whole_dimension()
{
  //! [constant_equal_v]
  auto head = kwk::first(3);

  static_assert(kwk::__::constant_equal_v<decltype(head.start()), 0>);
  static_assert(kwk::__::constant_equal_v<decltype(head.step()), 1>);
  static_assert(!kwk::__::constant_equal_v<decltype(head.step()), 2>);
  static_assert(!kwk::__::constant_equal_v<decltype(head.stop()), 3>);
  //! [constant_equal_v]

  //! [canonical_slicer_v]
  auto block = kwk::shape {2_c, 3_c};
  auto whole = kwk::to_slicer(kwk::_);

  static_assert(kwk::__::canonical_slicer_v<decltype(whole)>);
  static_assert(kwk::__::canonical_slicer_v<decltype(kwk::between(0_c, kwk::end))>);
  static_assert(!kwk::__::canonical_slicer_v<decltype(kwk::first(2))>);
  static_assert(std::same_as<decltype(kwk::slice_extent(block, whole)), decltype(block)>);
  //! [canonical_slicer_v]
}

void indices_of_a_run()
{
  //! [run]
  constexpr kwk::__::run r = kwk::__::run_over(kwk::slicer {6, 2, -1}, 7);

  static_assert(r.first == 6 && r.count == 4 && r.step == -1);
  static_assert(r.first + (r.count - 1) * r.step == 3);
  //! [run]
}

void run_of_two_bounds()
{
  //! [run_between]
  constexpr auto direct = kwk::__::run_between(1, 8, 3);
  constexpr auto sliced = kwk::__::run_over(kwk::slicer {1, 8, 3}, 10);

  static_assert(direct.first == 1 && direct.count == 3 && direct.step == 3);
  static_assert(sliced.first == 1 && sliced.count == 3 && sliced.step == 3);
  static_assert(kwk::__::run_between(5, 2, 1).count == 0);
  static_assert(kwk::__::run_between(4, 5, 3).step == 1);
  //! [run_between]
}

void run_of_two_runs()
{
  //! [run_within]
  constexpr auto outer = kwk::__::run_over(kwk::slicer {7, 0, -1}, 8);
  constexpr auto inner = kwk::__::run_over(kwk::every(2), outer.count);
  constexpr auto both  = kwk::__::run_within(outer, inner);

  static_assert(outer.first == 7 && outer.count == 7 && outer.step == -1);
  static_assert(inner.first == 0 && inner.count == 4 && inner.step == 2);
  static_assert(both.first == 7 && both.count == 4 && both.step == -2);
  //! [run_within]
}

void index_of_a_bound()
{
  //! [bound_at]
  constexpr auto tail = kwk::last(2);

  static_assert(kwk::__::bound_at(tail.start(), 7, 0) == 5);
  static_assert(kwk::__::bound_at(tail.stop(), 7, 0) == 7);
  static_assert(kwk::__::bound_at(kwk::end / 2, 7, 0) == 3);
  static_assert(kwk::__::bound_at(-3, 7, 0) == -3);
  static_assert(kwk::__::bound_at(kwk::_, 7, 7) == 7);
  //! [bound_at]
}

void run_on_an_extent()
{
  //! [run_over]
  constexpr auto clamped = kwk::__::run_over(kwk::slicer {-2, 17, 1}, 7);
  constexpr auto down    = kwk::__::run_over(kwk::every(-3), 7);

  static_assert(clamped.first == 0 && clamped.count == 7 && clamped.step == 1);
  static_assert(down.first == 6 && down.count == 3 && down.step == -3);
  static_assert(kwk::__::run_over(kwk::last(2), 7).first == 5);
  //! [run_over]

  //! [run_over_sub_slicer]
  constexpr auto nested = kwk::every(2)[ kwk::drop_first(1) ];
  constexpr auto r      = kwk::__::run_over(nested, 9);

  static_assert(r.first == 2 && r.count == 4 && r.step == 2);
  //! [run_over_sub_slicer]
}

void run_without_an_extent()
{
  //! [run_alone]
  constexpr auto up     = kwk::__::run_alone(kwk::slicer {1, 8, 3});
  constexpr auto down   = kwk::__::run_alone(kwk::slicer {2, kwk::_, -1});
  constexpr auto before = kwk::__::run_alone(kwk::slicer {-2, 3, 1});

  static_assert(up.first == 1 && up.count == 3 && up.step == 3);
  static_assert(down.first == 2 && down.count == 3 && down.step == -1);
  static_assert(before.first == -2 && before.count == 5);
  static_assert(*kwk::slicer {1, 8, 3}.begin() == up.first);
  //! [run_alone]

  //! [run_alone_sub_slicer]
  constexpr auto nested = kwk::slicer {0, 10, 2}[ kwk::drop_first(1) ];
  constexpr auto r      = kwk::__::run_alone(nested);

  static_assert(r.first == 2 && r.count == 4 && r.step == 2);
  static_assert(*nested.begin() == 2);
  //! [run_alone_sub_slicer]
}

void slice_of_a_slice()
{
  //! [sub_slicer]
  int  data[ 8 ] = {0, 10, 20, 30, 40, 50, 60, 70};
  auto v         = kwk::view(kwk::source = data, kwk::shape {8});
  auto nested    = kwk::drop_first(2)[ kwk::every(3) ];

  static_assert(std::same_as<decltype(nested.outer), decltype(kwk::drop_first(2))>);
  static_assert(std::same_as<decltype(nested.inner), decltype(kwk::every(3))>);
  expect(v[ nested ][ 1 ] == 50);
  expect(v[ kwk::drop_first(2) ][ kwk::every(3) ][ 1 ] == 50);
  //! [sub_slicer]
}

void index_beside_a_slicer()
{
  //! [index_slicer]
  int  data[ 6 ] = {0, 1, 2, 10, 11, 12};
  auto v   = kwk::view(kwk::source = data, kwk::shape {2, 3}, kwk::base_index = kwk::fortran_index);
  auto row = v[ 2, kwk::_ ];
  auto [ first, rows ] = v->layout()[ kwk::__::index_slicer {1}, kwk::_ ];

  static_assert(kwk::slice_extent(2, kwk::__::index_slicer {1}) == 1);
  static_assert(kwk::slice_stride(3, kwk::__::index_slicer {1}) == 3);
  expect(get<0>(first) == 1 && rows.shape() == row->shape());
  expect(row[ 1, 3 ] == 12);
  //! [index_slicer]
}

void step_of_a_slice()
{
  //! [axis_step]
  constexpr auto wide   = kwk::__::axis_step(7, kwk::every(3));
  constexpr auto single = kwk::__::axis_step(7, kwk::slicer {4, 5, 3});
  constexpr auto fixed  = kwk::__::axis_step(7, kwk::slicer {4, 5, 3_c});

  static_assert(wide.step() == 3);
  static_assert(single.step() == 1);
  static_assert(fixed.step() == 3 && fixed.start() == 4);
  static_assert(std::same_as<decltype(kwk::__::axis_step(kwk::shape {2_c, 3_c}, kwk::every(1))),
                             decltype(kwk::every(1))>);
  //! [axis_step]
}

void steps_of_a_slice()
{
  //! [stepped]
  constexpr auto table = kwk::make_layout(kwk::shape {4, 7}, kwk::order::row_major);
  constexpr auto slice = kumi::tuple {
      kwk::to_slicer(kwk::_), kwk::slicer {4, 5, 3}
  };
  constexpr auto steps = kwk::__::stepped(table.shape(), slice);

  static_assert(get<1>(steps).step() == 1);
  static_assert(get<1>(kwk::restride(table.stride(), slice)) == 3);
  static_assert(get<1>(get<1>(table[ kwk::_, kwk::slicer {4, 5, 3} ]).stride()) == 1);
  //! [stepped]
}

void first_index_of_a_slice()
{
  //! [axis_origin]
  constexpr auto corner = kwk::origin(kwk::shape {4, 7}, kwk::_, kwk::last(2));

  static_assert(kwk::__::axis_origin(7, kwk::last(2)) == 5);
  static_assert(kwk::__::axis_origin(7, kwk::every(-3)) == 6);
  static_assert(kwk::__::axis_origin(7, kwk::slicer {-3, 4, 1}) == 0);
  static_assert(decltype(kwk::__::axis_origin(7_c, kwk::slicer {2_c, kwk::end, 1_c}))::value == 2);
  static_assert(get<0>(corner) == 0 && get<1>(corner) == 5);

  constexpr auto inner = kwk::__::axis_origin(kwk::shape {2_c, 3_c}, kwk::to_slicer(kwk::_));
  static_assert(get<0>(inner) == 0 && get<1>(inner) == 0);
  //! [axis_origin]

  //! [axis_origin_index_slicer]
  constexpr auto pick  = kwk::__::index_slicer {2};
  constexpr auto start = kwk::origin(kwk::shape {4, 7}, pick, kwk::last(2));

  static_assert(kwk::__::axis_origin(4, pick) == 2);
  static_assert(get<0>(start) == 2 && get<1>(start) == 5);
  //! [axis_origin_index_slicer]
}

void signed_domain()
{
  //! [to_int64]
  constexpr auto top  = std::numeric_limits<std::int64_t>::max() / 4;
  constexpr auto open = kwk::slicer {2_c, std::numeric_limits<std::uint64_t>::max(), 1};

  static_assert(kwk::__::to_int64(open.start()) == 2);
  static_assert(kwk::__::to_int64(open.stop()) == top);
  static_assert(kwk::__::to_int64(std::numeric_limits<std::int64_t>::min()) == -top);
  static_assert(kwk::__::run_over(open, 7).count == 5);
  //! [to_int64]

  //! [signed_operand]
  constexpr std::size_t count = 2;
  constexpr auto        bound = kwk::end - count;

  static_assert(std::same_as<decltype(kwk::__::signed_operand(count)), std::int64_t>);
  static_assert(std::same_as<decltype(kwk::__::signed_operand(-2)), int>);
  static_assert(bound.offset() == -2);
  static_assert(kwk::__::bound_at(bound, 7, 0) == 5);
  //! [signed_operand]
}

void sign_of_a_denominator()
{
  //! [is_negative]
  static_assert(kwk::__::is_negative(-2));
  static_assert(kwk::__::is_negative(kwk::fixed<-2>));
  static_assert(!kwk::__::is_negative(2U));
  //! [is_negative]

  //! [signed_product]
  static_assert(kwk::__::signed_product(-1, 2U) == -2);
  static_assert(std::same_as<decltype(kwk::__::signed_product(-1, 2U)), int>);
  //! [signed_product]

  //! [signed_order]
  static_assert(kwk::__::signed_order(1 * 1, -2 * 0, true) == std::strong_ordering::less);
  static_assert(kwk::__::signed_order(1 * 1, 0 * 2, false) == std::strong_ordering::greater);
  //! [signed_order]
}

void leaves_of_a_subscript()
{
  //! [subscript_position_v]
  static_assert(kwk::__::subscript_position_v<kumi::tuple<kwk::wildcard_t, int, kwk::wildcard_t>>);
  static_assert(!kwk::__::integral_position<kumi::tuple<kwk::wildcard_t, int>>);
  static_assert(!kwk::__::subscript_position_v<kumi::tuple<kwk::wildcard_t, double>>);
  //! [subscript_position_v]
}

int main()
{
  sign_of_a_denominator();
  leaves_of_a_subscript();
  classes_of_slicer();
  conversion_to_a_slicer();
  indices_of_a_subscript();
  indices_of_a_position();
  bounds_of_a_slicer();
  static_slicers();
  whole_dimension();
  indices_of_a_run();
  run_of_two_bounds();
  run_of_two_runs();
  index_of_a_bound();
  run_on_an_extent();
  run_without_an_extent();
  slice_of_a_slice();
  index_beside_a_slicer();
  step_of_a_slice();
  steps_of_a_slice();
  first_index_of_a_slice();
  signed_domain();
  std::cout << "slicing internals checked\n";
}
