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
#include <cstdlib>
#include <initializer_list>
#include <iostream>
#include <list>
#include <type_traits>
#include <utility>
#include <vector>

using namespace kwk::literals;

void expect(bool condition)
{
  if(!condition) std::exit(1);
}

void value_as_its_own_option()
{
  //! [self_property]
  constexpr auto shp = kwk::shape {2_c, 3_c};
  using grid_shape_t = std::remove_const_t<decltype(shp)>;

  static_assert(
      std::is_base_of_v<kwk::__::self_property<grid_shape_t, kwk::__::shape_id>, grid_shape_t>);
  static_assert(std::same_as<grid_shape_t::identifier_type, kwk::__::shape_id>);
  static_assert(grid_shape_t::label() == kwk::str {"Shape"});
  static_assert(shp(kwk::of_shape) == shp);
  static_assert(decltype(kwk::options {shp})::contains(kwk::of_shape));
  static_assert(!kumi::concepts::field<kwk::blob<kwk::heap_allocator>>);
  //! [self_property]
}

void lookup_in_a_bag()
{
  //! [maybe]
  static constexpr auto bag = kwk::options {
      kwk::shape {2_c, 3_c}
  };
  constexpr auto found  = kwk::get<kwk::of_shape>(bag);
  constexpr auto absent = kwk::get<kwk::of_stride>(bag);

  static_assert(found.has_value && found.value == kwk::shape {2_c, 3_c});
  static_assert(std::same_as<decltype(absent), kwk::__::maybe<void> const>);
  static_assert(absent.value_or(kwk::stride {3_c, 1_c}) == kwk::stride {3_c, 1_c});
  static_assert(absent.or_else([] { return 7; }).value == 7);
  static_assert(kumi::size_v<decltype(absent.as_tuple())> == 0);
  //! [maybe]
}

void options_without_the_source()
{
  //! [strip_fields]
  float data[ 6 ] = {};
  auto  bag       = kwk::options {
      kwk::source = data, kwk::shape {2_c, 3_c}
  };
  auto user = kwk::__::strip_fields<kwk::__::source_id>(bag);

  static_assert(bag.contains(kwk::source) && bag.contains(kwk::of_shape));
  static_assert(!user.contains(kwk::source) && user.contains(kwk::of_shape));
  //! [strip_fields]
}

void merge_of_two_bags()
{
  //! [right_merge]
  auto left = kwk::options {
      kwk::of_shape      = kwk::shape {2_c, 3_c},
      kwk::storage_order = kwk::order::column_major,
      kwk::kind          = kwk::as<int>()
  };
  auto right = kwk::options {
      kwk::of_shape = kwk::shape {4_c, 5_c},
         kwk::storage_order = kwk::order::row_major
  };
  auto merged   = kwk::right_merge(left, right);

  auto expected = kwk::options {
      kwk::kind          = kwk::as<int>(),
      kwk::of_shape      = kwk::shape {4_c, 5_c},
      kwk::storage_order = kwk::order::row_major
  };
  static_assert(std::same_as<decltype(merged), decltype(expected)>);
  //! [right_merge]
}

void left_merge_of_two_bags()
{
  //! [left_merge]
  auto left = kwk::options {
      kwk::of_shape      = kwk::shape {2_c, 3_c},
      kwk::storage_order = kwk::order::column_major,
      kwk::kind          = kwk::as<int>()
  };
  auto right = kwk::options {
      kwk::of_shape = kwk::shape {4_c, 5_c},
         kwk::storage_order = kwk::order::row_major
  };
  auto merged = kwk::left_merge(left, right);

  static_assert(std::same_as<decltype(merged), decltype(left)>);
  //! [left_merge]
}

void mark_of_a_table()
{
  //! [default_allocator]
  using kwk::__::default_allocator;
  auto t = kwk::table(kwk::shape {4}, kwk::as<float>());

  static_assert(std::same_as<default_allocator::identifier_type, default_allocator>);
  static_assert(default_allocator::label() == kwk::str {"Deduced Allocator"});
  static_assert(!kwk::concepts::allocator<default_allocator>);
  static_assert(std::same_as<kwk::storage_of_t<decltype(t)>, kwk::blob<kwk::heap_allocator>>);
  //! [default_allocator]
}

void bag_of_a_table()
{
  //! [deduce_allocator]
  float data[ 4 ] = {};
  auto  borrowed  = kwk::options {kwk::source = data, kwk::shape {4_c}};
  auto  owning    = kwk::options {kwk::source = data, kwk::shape {4_c}, kwk::__::deduce_allocator};
  using borrow_t  = decltype(kwk::view(kwk::source = data, kwk::shape {4_c}));
  using owner_t   = decltype(kwk::table(kwk::source = data, kwk::shape {4_c}));

  static_assert(std::same_as<decltype(kwk::builder(borrowed)), borrow_t>);
  static_assert(std::same_as<decltype(kwk::builder(owning)), owner_t>);
  //! [deduce_allocator]
}

void ownership_of_a_bag()
{
  //! [owns_region_of]
  float data[ 4 ] = {};
  auto  borrowed  = kwk::options {kwk::source = data};
  auto  deduced   = kwk::options {kwk::source = data, kwk::__::deduce_allocator};
  auto  chosen    = kwk::options {kwk::source = data, kwk::allocator = kwk::heap};

  static_assert(!kwk::__::owns_region_of<decltype(borrowed)>);
  static_assert(kwk::__::owns_region_of<decltype(deduced)>);
  static_assert(kwk::__::owns_region_of<decltype(chosen)>);
  //! [owns_region_of]
}

void kind_of_a_collection()
{
  //! [kind_option]
  using float_kind_t = kwk::__::kind_option<float>;
  auto t             = kwk::table(kwk::shape {4_c}, kwk::as<float>());

  static_assert(std::same_as<decltype(kwk::as<float>()), float_kind_t>);
  static_assert(std::same_as<std::remove_cvref_t<decltype(t->kind())>, float_kind_t>);
  static_assert(float_kind_t::itemsize == sizeof(float));
  static_assert(std::same_as<float_kind_t::element_type, float>);
  static_assert(kwk::as<float>() == kwk::real32 && kwk::as<float>() != kwk::real64);
  //! [kind_option]
}

void value_of_the_base_index_option()
{
  //! [base_index_option]
  float data[ 4 ] = {10.f, 20.f, 30.f, 40.f};
  auto  v         = kwk::view(kwk::source = data, kwk::shape {4_c}, kwk::base_index = -1_c);
  using option_t  = kwk::__::base_index_option<-1>;

  static_assert(std::is_empty_v<option_t> && option_t::value == -1);
  static_assert(static_cast<kwk::config::index_type>(option_t {}) == -1);
  static_assert(std::same_as<option_t::element_type, kwk::config::index_type>);
  static_assert(std::same_as<decltype(kwk::base_index = -1_c),
                             kumi::field<kwk::__::base_index_id, option_t>>);
  expect(v[ -1 ] == 10.f && v[ 2 ] == 40.f);
  //! [base_index_option]
}

void alignment_of_a_kind()
{
  //! [kind_alignment_v]
  auto t = kwk::table(kwk::shape {2_c, 3_c}, kwk::as<float>());

  static_assert(kwk::__::kind_alignment_v<float> == alignof(float));
  static_assert(kwk::__::kind_alignment_v<kumi::tuple<char, double>> == alignof(double));
  static_assert(std::same_as<kwk::storage_of_t<decltype(t)>,
                             kwk::blob<kwk::stack_allocator<6 * sizeof(float), alignof(float)>>>);
  //! [kind_alignment_v]
}

void callable_of_a_generator()
{
  //! [callable_option]
  constexpr auto twice  = [](kwk::config::position_type k) { return 2 * k; };
  constexpr auto option = (kwk::callable = twice);
  auto           g      = kwk::generator(twice, kwk::shape {4_c});

  static_assert(std::same_as<decltype(option)::value_type, kwk::config::position_type>);
  static_assert(option.generator()(3) == 6);
  static_assert(std::same_as<decltype(g->generator()), decltype(option.generator())>);
  expect(g[ 3 ] == 6);
  //! [callable_option]
}

void storage_of_a_callable()
{
  //! [callable_storage]
  constexpr auto twice = [](kwk::config::position_type k) { return 2 * k; };
  using stateless_t    = kwk::__::callable_storage<std::remove_const_t<decltype(twice)>>;
  using pointer_t =
      kwk::__::callable_storage<kwk::config::position_type (*)(kwk::config::position_type)>;

  static_assert(std::is_empty_v<stateless_t>);
  static_assert(sizeof(pointer_t) == sizeof(void*));
  static_assert(stateless_t {twice}.callable()(3) == 6);
  //! [callable_storage]
}

void callable_of_a_view_at_an_offset()
{
  //! [offset_callable]
  constexpr auto twice = [](kwk::config::position_type k) { return 2 * k; };
  using shifted_t      = kwk::__::offset_callable<std::remove_const_t<decltype(twice)>>;
  auto g               = kwk::generator(twice, kwk::shape {8_c});
  auto v               = kwk::view(kwk::source = g, kwk::offset = 3, kwk::shape {4_c});

  static_assert(shifted_t {twice, 3}(1) == twice(4));
  static_assert(std::same_as<decltype(v->generator()), shifted_t&>);
  expect(v[ 1 ] == g[ 4 ]);
  //! [offset_callable]
}

void generator_among_the_collections()
{
  //! [collection_function_backed_v]
  float data[ 4 ] = {};
  auto  v         = kwk::view(kwk::source = data);
  auto  g         = kwk::generator([](auto k) { return 2 * k; }, kwk::shape {4_c});

  static_assert(kwk::__::collection_function_backed_v<decltype(g)>);
  static_assert(!kwk::__::collection_function_backed_v<decltype(v)>);
  //! [collection_function_backed_v]
}

void ownership_of_a_collection()
{
  //! [owning_collection_v]
  float data[ 4 ] = {};
  auto  t         = kwk::table(kwk::source = data);
  auto  v         = kwk::view(kwk::source = data);
  auto  g         = kwk::generator([](auto k) { return 2 * k; }, kwk::shape {4_c});

  static_assert(kwk::__::owning_collection_v<decltype(t)>);
  static_assert(!kwk::__::owning_collection_v<decltype(v)>);
  static_assert(!kwk::__::owning_collection_v<decltype(g)>);
  //! [owning_collection_v]
}

void borrow_of_a_collection()
{
  //! [borrowable]
  float data[ 4 ] = {};
  auto  t         = kwk::table(kwk::source = data);
  auto  v         = kwk::view(kwk::source = data);

  static_assert(kwk::__::borrowable<decltype(t)&>);
  static_assert(!kwk::__::borrowable<decltype(t)>);
  static_assert(kwk::__::borrowable<decltype(v)>);
  //! [borrowable]
}

void concept_of_a_collection()
{
  //! [collection_like]
  float              data[ 4 ] = {};
  std::vector<float> values(4);
  auto               v = kwk::view(kwk::source = data);

  static_assert(kwk::__::collection_like<decltype(v)>);
  static_assert(kwk::concepts::collection<decltype(v)>);
  static_assert(!kwk::__::collection_like<decltype(values)>);
  //! [collection_like]
}

void view_of_a_temporary_table()
{
  //! [expiring_view]
  auto t         = kwk::table(kwk::shape {2_c, 3_c}, kwk::as<float>());
  using row_t    = decltype(std::move(t)[ 1 ]);
  using source_t = decltype(kwk::source = std::declval<row_t>());

  static_assert(std::same_as<row_t, kwk::__::expiring_view<decltype(t[ 1 ])>>);
  static_assert(std::invocable<decltype(kwk::table), source_t>);
  static_assert(!std::invocable<decltype(kwk::view), source_t>);
  //! [expiring_view]
}

void walk_of_a_shape()
{
  //! [for_each]
  constexpr auto visited = []
  {
    std::array<kwk::config::index_type, 6> seen {};
    std::size_t                            n = 0;
    kwk::__::for_each([ & ](auto i, auto j) { seen[ n++ ] = 10 * i + j; }, kwk::shape {2_c, 3_c});
    return seen;
  }();

  static_assert(visited == std::array<kwk::config::index_type, 6> {0, 1, 2, 10, 11, 12});
  //! [for_each]
}

void identifier_of_a_source()
{
  //! [source_id]
  float data[ 4 ] = {};
  auto  option    = (kwk::source = data);
  using source_t  = decltype((kwk::source));

  static_assert(std::same_as<source_t, kwk::__::source_id const&>);
  static_assert(std::same_as<decltype(option)::identifier_type, kwk::__::source_id>);
  static_assert(to_str(kwk::source) == kwk::str {"Source"});
  static_assert(std::is_assignable_v<source_t, float (&)[ 4 ]>);
  static_assert(!std::is_assignable_v<source_t, std::list<float>&>);
  //! [source_id]
}

void source_that_expires()
{
  //! [expiring_source_v]
  std::vector<float> values(4);
  using borrowed_t = decltype(kwk::source = values);
  using expiring_t = decltype(kwk::source = std::vector<float>(4));

  static_assert(!kwk::__::expiring_source_v<borrowed_t>);
  static_assert(kwk::__::expiring_source_v<expiring_t>);
  static_assert(std::invocable<decltype(kwk::table), expiring_t>);
  static_assert(!std::invocable<decltype(kwk::view), expiring_t>);
  //! [expiring_source_v]
}

void option_of_a_pointer()
{
  //! [pointer_option]
  float data[ 4 ] = {};
  auto  base      = kwk::config::preprocess_source<float*>::from(data);
  auto  option    = kwk::get<kwk::source>(base).value;

  static_assert(std::same_as<decltype(option), kwk::__::pointer_option<float*>>);
  static_assert(std::same_as<decltype(option)::value_type, float>);
  static_assert(base.contains(kwk::kind) && base.contains(kwk::of_shape));
  expect(option.data() == data);
  //! [pointer_option]
}

void pointer_of_a_pointer_source()
{
  //! [source_pointer_pointer]
  float data[ 4 ] = {};
  auto  base      = kwk::config::preprocess_source<float*>::from(data);
  auto  option    = kwk::get<kwk::source>(base).value;
  auto  v         = kwk::view(kwk::source = &data[ 0 ], kwk::shape {4_c});

  static_assert(std::same_as<decltype(option), kwk::__::pointer_option<float*>>);
  expect(source_pointer(option) == data);
  expect(static_cast<void*>(v->storage().data()) == data);
  //! [source_pointer_pointer]
}

void pointer_of_an_array_source()
{
  //! [source_pointer_array]
  float data[ 4 ] = {};
  auto  base      = kwk::config::preprocess_source<float (&)[ 4 ]>::from(data);
  auto  option    = kwk::get<kwk::source>(base).value;
  auto  v         = kwk::view(kwk::source = data);

  static_assert(std::same_as<decltype(option), kwk::__::array_option<float (&)[ 4 ]>>);
  expect(source_pointer(option) == data);
  expect(static_cast<void*>(v->storage().data()) == data);
  //! [source_pointer_array]
}

void pointer_of_a_range_source()
{
  //! [source_pointer_range]
  std::vector<float> values(4);
  auto               base   = kwk::config::preprocess_source<std::vector<float>&>::from(values);
  auto               option = kwk::get<kwk::source>(base).value;
  auto               v      = kwk::view(kwk::source = values);

  static_assert(std::same_as<decltype(option), kwk::__::range_option<std::vector<float>&>>);
  expect(source_pointer(option) == values.data());
  expect(static_cast<void*>(v->storage().data()) == values.data());
  //! [source_pointer_range]
}

void pointers_of_a_tuple_source()
{
  //! [source_pointer_tuple]
  float data[ 8 ] = {};
  auto  pointers  = kumi::tuple {&data[ 0 ], &data[ 4 ]};
  auto  base      = kwk::config::preprocess_source<decltype(pointers)>::from(pointers);
  auto  option    = kwk::get<kwk::source>(base).value;
  auto  v         = kwk::view(kwk::source = pointers, kwk::shape {4_c});

  static_assert(std::same_as<decltype(option), kwk::__::tuple_option<decltype(pointers)>>);
  expect(source_pointer(option) == pointers);
  expect(static_cast<void*>(v->storage().data()) == data);
  //! [source_pointer_tuple]
}

void tuple_of_pointers()
{
  //! [is_pointer_tuple_v]
  struct columns
  {
    float xs[ 4 ];
    int   ys[ 4 ];
  };
  columns    data {};
  auto const fields = kumi::tuple {&data.xs[ 0 ], &data.ys[ 0 ]};
  auto       v      = kwk::view(kwk::source = fields, kwk::shape {4_c});

  static_assert(kwk::__::is_pointer_tuple_v<kumi::tuple<float*, int const*>>);
  static_assert(!kwk::__::is_pointer_tuple_v<kumi::tuple<float*, int>>);
  static_assert(!kwk::__::is_pointer_tuple_v<kumi::tuple<float*> const&>);
  static_assert(std::same_as<kwk::value_type<decltype(v)>, kumi::tuple<float, int>>);
  //! [is_pointer_tuple_v]
}

void collection_as_a_source()
{
  //! [collection_source_option]
  using kwk::__::collection_source_option;
  auto t        = kwk::table(kwk::shape {4_c}, kwk::as<float>());
  using owner_t = decltype(t);
  auto option   = kwk::config::preprocess_source<owner_t&>::from(t);
  using moved_t = decltype(kwk::config::preprocess_source<owner_t>::from(std::declval<owner_t>()));

  static_assert(std::same_as<decltype(option), collection_source_option<owner_t, false>>);
  static_assert(std::same_as<moved_t, collection_source_option<owner_t, true>>);
  expect(&option.collection() == &t);
  //! [collection_source_option]
}

void source_option_of_a_collection()
{
  //! [is_collection_source_option_of]
  float data[ 4 ] = {};
  auto  v         = kwk::view(kwk::source = data);
  using over_v_t  = decltype(kwk::config::preprocess_source<decltype(v)&>::from(v));
  using base_t    = decltype(kwk::config::preprocess_source<float (&)[ 4 ]>::from(data));

  static_assert(kwk::__::is_collection_source_option_of<over_v_t>());
  static_assert(!kwk::__::is_collection_source_option_of<kwk::__::pointer_option<float*>>());
  static_assert(!kwk::__::is_collection_source_option_of<base_t>());
  static_assert(kwk::__::bag_holds_collection<decltype(kwk::options {kwk::source = v})>);
  //! [is_collection_source_option_of]
}

void value_of_the_source_of_a_bag()
{
  //! [slot_value_of]
  float data[ 4 ] = {};
  auto  sourced   = kwk::options {kwk::source = data};
  auto  bare      = kwk::options {kwk::shape {4_c}};
  using found_t   = decltype(kwk::get<kwk::source>(sourced));
  using absent_t  = decltype(kwk::get<kwk::source>(bare));
  using base_t    = decltype(kwk::config::preprocess_source<float (&)[ 4 ]>::from(data));

  static_assert(std::same_as<decltype(kwk::__::slot_value_of<found_t>())::type, base_t>);
  static_assert(std::same_as<kwk::__::source_slot_t<absent_t>, void>);
  //! [slot_value_of]
}

void components_of_a_collection_source()
{
  //! [source_components]
  auto t        = kwk::table(kwk::shape {2_c, 3_c}, kwk::as<float>());
  using parts_t = kwk::__::source_components<decltype(t)>;
  using order_t = std::remove_const_t<decltype(kwk::order::row_major)>;

  static_assert(std::same_as<parts_t::element_type, float>);
  static_assert(std::same_as<parts_t::shape_type, decltype(kwk::shape {2_c, 3_c})>);
  static_assert(std::same_as<parts_t::order_type, order_t>);
  //! [source_components]
}

void offset_of_a_bag()
{
  //! [rebase_offset_of]
  constexpr auto offset_bag = kwk::options {
      kwk::offset = 3, kwk::shape {1_c, 3_c}
  };
  constexpr auto plain_bag = kwk::options {
      kwk::shape {2_c, 3_c}
  };
  using offset_t = decltype(kwk::__::rebase_offset_of(offset_bag));

  static_assert(std::same_as<offset_t, kwk::config::position_type>);
  static_assert(kwk::__::rebase_offset_of(offset_bag) == 3);
  static_assert(kwk::__::rebase_offset_of(plain_bag) == 0);
  //! [rebase_offset_of]
}

void initializer_list_as_a_source()
{
  //! [make_il_source]
  using bag_t = decltype(kwk::__::make_il_source(std::initializer_list<int> {1, 2, 3, 4}));
  auto t      = kwk::table({1, 2, 3, 4});

  static_assert(bag_t::contains(kwk::source) && bag_t::contains(kwk::kind));
  static_assert(!bag_t::contains(kwk::of_shape));
  expect(t->shape() == kwk::shape {4});
  expect(t[ 2 ] == 3);
  //! [make_il_source]
}

void nested_array_as_a_source()
{
  //! [nested_array_source_v]
  int data[ 2 ][ 3 ] = {
      {1, 2, 3},
      {4, 5, 6}
  };
  auto t = kwk::table(kwk::source = data, kwk::storage_order = kwk::order::column_major);

  static_assert(kwk::__::nested_array_source_v<kwk::__::array_option<int (&)[ 2 ][ 3 ]>>);
  static_assert(!kwk::__::nested_array_source_v<kwk::__::array_option<int (&)[ 6 ]>>);
  expect(t[ 1, 0 ] == 4 && t[ 0, 2 ] == 3);
  //! [nested_array_source_v]
}

void element_of_a_nested_list()
{
  //! [il_at]
  std::initializer_list<std::initializer_list<int>> list = {
      {1, 2, 3},
      {4, 5, 6}
  };
  auto t = kwk::table(
      {
          {1, 2, 3},
          {4, 5, 6}
  },
      kwk::storage_order = kwk::order::column_major);

  expect(kwk::__::il_at(list, kumi::tuple {1, 0}) == 4);
  expect(t[ 1, 0 ] == 4 && t[ 0, 2 ] == 3);
  //! [il_at]
}

int main()
{
  value_as_its_own_option();
  lookup_in_a_bag();
  options_without_the_source();
  merge_of_two_bags();
  left_merge_of_two_bags();
  mark_of_a_table();
  bag_of_a_table();
  ownership_of_a_bag();
  kind_of_a_collection();
  value_of_the_base_index_option();
  alignment_of_a_kind();
  callable_of_a_generator();
  storage_of_a_callable();
  callable_of_a_view_at_an_offset();
  generator_among_the_collections();
  ownership_of_a_collection();
  borrow_of_a_collection();
  concept_of_a_collection();
  view_of_a_temporary_table();
  walk_of_a_shape();
  identifier_of_a_source();
  source_that_expires();
  option_of_a_pointer();
  pointer_of_a_pointer_source();
  pointer_of_an_array_source();
  pointer_of_a_range_source();
  pointers_of_a_tuple_source();
  tuple_of_pointers();
  collection_as_a_source();
  source_option_of_a_collection();
  value_of_the_source_of_a_bag();
  components_of_a_collection_source();
  offset_of_a_bag();
  initializer_list_as_a_source();
  element_of_a_nested_list();
  nested_array_as_a_source();
  std::cout << "options internals checked\n";
}
