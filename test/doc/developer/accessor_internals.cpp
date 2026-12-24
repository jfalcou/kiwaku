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

void option_of_the_pipeline()
{
  //! [accessor]
  float data[ 3 ] = {1.f, 2.f, 3.f};
  auto  origin    = kwk::view(kwk::source = data, kwk::shape {3_c}, kwk::clamp);
  auto  chain     = kwk::pipeline {kwk::mirror, kwk::affine};
  auto  same      = kwk::view(kwk::source = origin);
  auto  other     = kwk::view(kwk::source = origin, kwk::__::accessor = chain);

  static_assert(
      std::same_as<kwk::accessor_of_t<decltype(same)>, kwk::accessor_of_t<decltype(origin)>>);
  static_assert(std::same_as<kwk::accessor_of_t<decltype(other)>, decltype(chain)>);
  expect(same[ 3 ] == 3.f && other[ 3 ] == 2.f);
  //! [accessor]
}

void base_of_a_pipeline()
{
  //! [base_t]
  float data[ 4 ] = {10.f, 20.f, 30.f, 40.f};
  auto  t         = kwk::table(kwk::source = data, kwk::shape {4_c}, kwk::fortran_index);
  using chain_t   = kwk::accessor_of_t<decltype(t)>;
  using origin_t  = kwk::__::base_t<kwk::config::index_type {1}>;

  static_assert(std::same_as<chain_t, kwk::pipeline<kwk::__::affine_t, origin_t>>);
  static_assert(sizeof(chain_t) == 1 && get<0>(origin_t {}.origins<1>()) == 1);
  static_assert(chain_t {}.resolve(kumi::tuple {3}, kwk::shape {4_c}, kwk::stride {1_c}) == 2);
  expect(t[ 1 ] == 10.f && t[ 4 ] == 40.f);

  constexpr auto per_axis = kwk::__::base_t<1, -2> {};
  static_assert(per_axis.origins<2>() ==
                kumi::tuple {kwk::config::index_type {1}, kwk::config::index_type {-2}});
  static_assert(per_axis.tail<1>().origins<1>() == kumi::tuple {kwk::config::index_type {-2}});
  //! [base_t]
}

void kinds_of_a_base()
{
  //! [is_base_v]
  static_assert(kwk::__::is_base_v<kwk::__::base_t<1>> && kwk::__::is_base_v<kwk::__::base_t<>>);
  static_assert(!kwk::__::is_base_v<kwk::__::affine_t>);
  //! [is_base_v]

  //! [is_zero_base_v]
  static_assert(kwk::__::is_zero_base_v<kwk::__::base_t<0>> &&
                kwk::__::is_zero_base_v<kwk::__::base_t<0, 0>>);
  static_assert(!kwk::__::is_zero_base_v<kwk::__::base_t<0, 1>> &&
                !kwk::__::is_zero_base_v<kwk::__::base_t<kwk::_>>);
  //! [is_zero_base_v]
}

void subtraction_of_the_bases()
{
  //! [base_offset]
  constexpr auto bases = kwk::__::base_t<1, 0> {};
  static_assert(kwk::__::base_offset(bases, kwk::stride {3_c, 1_c}) == 3);
  static_assert(kwk::__::base_offset(kwk::__::base_t<2> {}, kwk::stride {3_c, 1_c}) == 8);
  //! [base_offset]

  //! [apply_base]
  static_assert(kwk::__::apply_base(kumi::tuple {2, 3}, kwk::__::base_t<1> {}) ==
                kumi::tuple {1, 2});
  static_assert(kwk::__::apply_base(kumi::tuple {2, 3}, kwk::__::base_t<1, -2> {}) ==
                kumi::tuple {1, 5});
  //! [apply_base]

  //! [based_at]
  float data[ 6 ] = {0.f, 1.f, 2.f, 3.f, 4.f, 5.f};
  auto  v         = kwk::view(
      kwk::source = data, kwk::shape {2_c, 3_c}, kwk::base_index = kumi::tuple {1_c, -2_c});
  expect(kwk::__::based_at(v, 0, 0) == 0.f && kwk::__::based_at(v, 1, 2) == 5.f);
  //! [based_at]
}

void finder_of_a_collection()
{
  //! [associative_option]
  std::array<float, 3> data = {1.f, 2.f, 3.f};
  std::array<int, 3>   keys = {10, 20, 30};
  auto                 t    = kwk::table(kwk::source   = data,
                                         kwk::of_shape = kwk::shape {3_c},
                                         kwk::finder   = kwk::associative(keys, 2));
  using finder_t            = std::remove_cvref_t<decltype(t->finder())>;

  static_assert(std::same_as<finder_t, kwk::__::associative_option<kwk::__::lookup<int, 3>>>);
  static_assert(std::same_as<finder_t::identifier_type, kwk::__::finder_id>);
  static_assert(kwk::is_finder_v<finder_t>);
  expect(t[ 20 ] == 2.f && t[ 99 ] == 3.f);
  //! [associative_option]

  //! [lookup]
  constexpr std::array<int, 3> codes  = {10, 20, 30};
  constexpr auto               search = kwk::associative(codes, 2);

  static_assert(std::is_base_of_v<kwk::__::lookup<int, 3>, decltype(search)>);
  static_assert(search.resolve(20) == 1);
  static_assert(search.resolve(99) == search.fallback);
  static_assert(search.keys == codes && search.fallback == 2);
  //! [lookup]
}

void rule_of_a_restriction()
{
  //! [clamp_t]
  constexpr auto shape = kwk::shape {3_c, 4_c};
  constexpr auto rule  = kwk::__::clamp_t {};

  static_assert(std::is_base_of_v<kwk::__::clamp_t, decltype(kwk::clamp)>);
  static_assert(rule(kumi::tuple {-2, 9}, shape) == kumi::tuple {0, 3});
  static_assert(rule(kumi::tuple {1, 2}, shape) == kumi::tuple {1, 2});
  static_assert(rule.domain(shape).base == kumi::tuple {0, 0});
  static_assert(rule.domain(shape).box.shape() == shape);
  //! [clamp_t]
}

void option_of_a_boundary()
{
  //! [boundary_option]
  float data[ 4 ] = {1.f, 2.f, 3.f, 4.f};
  auto  v         = kwk::view(kwk::source = data, kwk::shape {4_c}, kwk::boundary = kwk::clamp);
  using option_t  = kwk::__::boundary_option<kwk::__::clamp_t>;
  using chain_t   = kwk::pipeline<option_t, kwk::__::affine_t>;

  static_assert(std::same_as<decltype(kwk::bounds<kwk::__::clamp_t>()), option_t>);
  static_assert(std::same_as<kwk::accessor_of_t<decltype(v)>, chain_t>);
  static_assert(kwk::is_restriction_v<option_t> && !kwk::is_extension_v<option_t>);
  expect(v[ -1 ] == 1.f && v[ 9 ] == 4.f);
  //! [boundary_option]
}

void role_of_a_rule()
{
  //! [is_restriction_leaf_v]
  using wrap_option = std::remove_const_t<decltype(kwk::wrap)>;

  static_assert(kwk::__::is_restriction_leaf_v<kwk::__::wrap_t>);
  static_assert(!kwk::__::is_restriction_leaf_v<kwk::extend_t<1>>);
  static_assert(kwk::is_restriction_v<wrap_option> && kwk::is_boundary_v<wrap_option>);
  //! [is_restriction_leaf_v]

  //! [is_extension_leaf_v]
  using extend_option = std::remove_const_t<decltype(kwk::extend<1>)>;

  static_assert(kwk::__::is_extension_leaf_v<kwk::extend_t<1>>);
  static_assert(!kwk::__::is_extension_leaf_v<kwk::__::wrap_t>);
  static_assert(kwk::is_extension_v<extend_option> && kwk::is_boundary_v<extend_option>);
  //! [is_extension_leaf_v]
}

void window_of_a_halo()
{
  //! [make_window]
  constexpr auto shape = kwk::shape {3_c, 4_c};
  constexpr auto wide  = kwk::__::make_window(kumi::tuple {-2, -1}, kumi::tuple {7, 6});

  static_assert(wide.base == kumi::tuple {-2, -1});
  static_assert(wide.box.shape() == kwk::shape {7, 6});
  static_assert(wide.box.stride() == kwk::stride {1, 1});
  static_assert(kwk::extend<2, 1>.domain(shape).base == wide.base);
  static_assert(kwk::extend<2, 1>.domain(shape).box.shape() == wide.box.shape());
  //! [make_window]
}

void window_of_a_shape()
{
  //! [identity_window]
  constexpr auto shape = kwk::shape {3_c, 4_c};
  constexpr auto wide  = kwk::__::identity_window(
      shape,
      [](auto) { return -1; },
      [](auto n) { return static_cast<kwk::config::index_type>(n) + 2; });

  static_assert(wide.base == kumi::tuple {-1, -1});
  static_assert(wide.box.shape() == kwk::shape {5, 6});
  static_assert(kwk::extend<1>.domain(shape).box.shape() == wide.box.shape());
  //! [identity_window]
}

void coordinates_and_extents()
{
  //! [map_zipped]
  constexpr auto shape    = kwk::shape {3_c, 4_c};
  constexpr auto reversed = [](auto t, auto n)
  { return static_cast<kwk::config::index_type>(n) - 1 - t; };

  static_assert(kwk::__::map_zipped(kumi::tuple {0, 1}, shape, reversed) == kumi::tuple {2, 2});
  static_assert(kwk::__::map_zipped(kumi::tuple {2, 3}, shape, reversed) == kumi::tuple {0, 0});
  //! [map_zipped]
}

void stage_of_a_callable()
{
  //! [continuous_t]
  float data[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  truncate  = [](auto const& p, auto const&)
  { return kumi::tuple {static_cast<kwk::config::index_type>(get<0>(p))}; };
  auto t        = kwk::table(kwk::source = data, kwk::shape {6_c}, kwk::continuous = truncate);
  using stage_t = kwk::__::continuous_t<decltype(truncate)>;
  using chain_t = kwk::pipeline<stage_t, kwk::__::affine_t>;

  static_assert(std::same_as<kwk::accessor_of_t<decltype(t)>, chain_t>);
  static_assert(kwk::is_continuous_v<stage_t> && !kwk::is_continuous_v<decltype(truncate)>);
  expect(t[ 2.9 ] == 3.f);
  //! [continuous_t]
}

void sink_of_a_pipeline()
{
  //! [affine_t]
  auto t = kwk::table(kwk::shape {3_c, 4_c}, kwk::as<float>());

  static_assert(std::same_as<kwk::accessor_of_t<decltype(t)>, kwk::pipeline<kwk::__::affine_t>>);
  static_assert(std::same_as<decltype(kwk::affine), kwk::__::affine_t const>);
  static_assert(kwk::__::affine_t {}(kumi::tuple {1, 3}, kwk::stride {4_c, 1_c}) == 7);
  static_assert(kwk::is_traversal_v<kwk::__::affine_t> && !kwk::is_parametric_v<kwk::__::affine_t>);
  //! [affine_t]
}

void members_of_a_pipeline()
{
  //! [kwk_pipeline]
  using base_1          = kwk::__::base_t<kwk::config::index_type {1}>;
  constexpr auto shape  = kwk::shape {5_c};
  constexpr auto stride = kwk::stride {1_c};
  constexpr auto chain  = kwk::pipeline {kwk::extend<2>, kwk::affine, base_1 {}};
  using chain_t         = std::remove_const_t<decltype(chain)>;

  static_assert(chain_t::has_base && !chain_t::base_foldable && !chain_t::continuous);
  static_assert(get<0>(chain.base_origins<1>()) == 1 &&
                chain.locate(kumi::tuple {0}, shape) == kumi::tuple {-1});
  static_assert(chain.resolve(kumi::tuple {3}, shape, stride) == 2);
  static_assert(chain.domain(shape).base == kumi::tuple {-1});
  static_assert(chain.indexes(0, shape).start() == -1 && chain.indexes(0, shape).stop() == 8);
  static_assert(sizeof(kwk::pipeline<kwk::__::affine_t, kwk::__::base_t<kwk::_>>) ==
                sizeof(kwk::config::size_type));
  //! [kwk_pipeline]
}

void composition_of_stages()
{
  //! [operator_pipe]
  using clamp_option   = std::remove_const_t<decltype(kwk::clamp)>;
  using base_1         = kwk::__::base_t<kwk::config::index_type {1}>;
  constexpr auto front = kwk::pipeline {kwk::clamp, base_1 {}};
  constexpr auto back  = kwk::pipeline {kwk::affine, base_1 {}};

  static_assert(std::same_as<decltype(front | kwk::affine),
                             kwk::pipeline<clamp_option, kwk::__::affine_t, base_1>>);
  static_assert(
      std::same_as<decltype(kwk::clamp | back), kwk::pipeline<clamp_option, kwk::__::affine_t>>);
  static_assert((4_c | 1) == 5);
  //! [operator_pipe]

  //! [pipe_operand_v]
  using back_t = std::remove_const_t<decltype(back)>;

  static_assert(kwk::__::pipe_operand_v<clamp_option> && kwk::__::pipe_operand_v<back_t>);
  static_assert(kwk::__::pipe_operand_v<base_1> && !kwk::__::pipe_operand_v<int>);
  //! [pipe_operand_v]
}

void curves_of_the_parametric_sinks()
{
  //! [morton]
  constexpr auto table = kwk::shape {2_c, 8_c};

  static_assert(kwk::morton(kumi::tuple {0, 1}, table) == 1);
  static_assert(kwk::morton(kumi::tuple {1, 0}, table) == 2);
  static_assert(kwk::morton(kumi::tuple {1, 5}, table) == 11);
  static_assert(kwk::is_traversal_v<kwk::__::morton_t> && kwk::is_parametric_v<kwk::__::morton_t>);
  //! [morton]

  //! [hilbert]
  constexpr auto square = kwk::shape {4_c, 4_c};

  static_assert(kwk::hilbert(kumi::tuple {0, 0}, square) == 0);
  static_assert(kwk::hilbert(kumi::tuple {2, 0}, square) == 4);
  static_assert(kwk::hilbert(kumi::tuple {0, 3}, square) == 15);
  static_assert(kwk::is_traversal_v<kwk::__::hilbert_t> &&
                kwk::is_parametric_v<kwk::__::hilbert_t>);
  //! [hilbert]
}

int main()
{
  option_of_the_pipeline();
  base_of_a_pipeline();
  kinds_of_a_base();
  subtraction_of_the_bases();
  finder_of_a_collection();
  rule_of_a_restriction();
  option_of_a_boundary();
  role_of_a_rule();
  window_of_a_halo();
  window_of_a_shape();
  coordinates_and_extents();
  stage_of_a_callable();
  sink_of_a_pipeline();
  members_of_a_pipeline();
  composition_of_stages();
  curves_of_the_parametric_sinks();
  std::cout << "accessor internals checked\n";
}
