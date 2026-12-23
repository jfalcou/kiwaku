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
#include <cstdint>
#include <cstdlib>
#include <initializer_list>
#include <iostream>
#include <limits>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

using namespace kwk::literals;

void expect(bool condition)
{
  if(!condition) std::exit(1);
}

//! [account]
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
//! [account]

void class_of_the_builder()
{
  //! [builder_t]
  float data[ 6 ] = {};
  auto  bag       = kwk::options {
      kwk::source = data, kwk::shape {2_c, 3_c}
  };
  auto v = kwk::view(kwk::source = data, kwk::shape {2_c, 3_c});

  static_assert(std::same_as<decltype(kwk::builder), kwk::__::builder_t const>);
  static_assert(std::same_as<decltype(kwk::builder(bag)), decltype(v)>);
  static_assert(!std::invocable<kwk::__::builder_t, decltype(kwk::options {kwk::shape {6_c}})>);
  //! [builder_t]
}

void shape_of_a_list_of_records()
{
  //! [drop_field_axis]
  using record           = kumi::tuple<int, int>;
  constexpr auto written = kwk::shape {2, 4};
  auto           t       = kwk::table(
      {
          {1, 2, 3, 4},
          {5, 6, 7, 8}
  },
      kwk::as<record>());

  static_assert(kwk::__::drop_field_axis(written) == kwk::shape {4});
  expect(t->shape() == kwk::shape {4});
  //! [drop_field_axis]
}

void pointers_of_the_fields()
{
  //! [check_pointer_source]
  using record  = kumi::tuple<int, float>;
  auto t        = kwk::table(kwk::shape {4_c}, kwk::as<record>());
  auto record0  = t[ 0 ];
  auto pointers = kumi::tuple {&kumi::get<0>(record0), &kumi::get<1>(record0)};
  auto v        = kwk::view(kwk::source = pointers, kwk::shape {4_c});

  kwk::__::check_pointer_source(v->topology(), pointers);
  expect(v->topology().offset<1>() == 4 * sizeof(int));
  //! [check_pointer_source]
}

void size_of_a_record()
{
  //! [whole_record_v]
  using record = kumi::tuple<double, int>;
  using aos_t  = std::remove_cv_t<decltype(kwk::order::aos)>;
  using soa_t  = std::remove_cv_t<decltype(kwk::order::soa)>;

  static_assert(kwk::__::whole_record_v<record, aos_t>);
  static_assert(kumi::size_v<account> == 2 && sizeof(account) > sizeof(record));
  static_assert(!kwk::__::whole_record_v<account, aos_t>);
  static_assert(kwk::__::whole_record_v<account, soa_t>);
  //! [whole_record_v]
}

void region_inside_the_table()
{
  //! [inline_region_v]
  auto small           = kwk::table(kwk::shape {4_c}, kwk::as<float>());
  auto large           = kwk::table(kwk::shape {2048_c}, kwk::as<float>());
  using order_t        = std::remove_cvref_t<decltype(small->order())>;
  using small_shape_t  = kwk::shape_of_t<decltype(small)>;
  using small_stride_t = kwk::stride_of_t<decltype(small)>;
  using large_shape_t  = kwk::shape_of_t<decltype(large)>;
  using large_stride_t = kwk::stride_of_t<decltype(large)>;

  static_assert(kwk::__::inline_region_v<float, small_shape_t, small_stride_t, order_t>);
  static_assert(!kwk::__::inline_region_v<float, large_shape_t, large_stride_t, order_t>);
  static_assert(2048 * sizeof(float) > kwk::config::stack_limit());
  //! [inline_region_v]
}

void storage_of_a_bag()
{
  //! [make_storage]
  float data[ 4 ]     = {};
  auto  v             = kwk::view(kwk::source = data, kwk::shape {4_c});
  using borrow_t      = decltype(v);
  using view_shape_t  = kwk::shape_of_t<borrow_t>;
  using view_stride_t = kwk::stride_of_t<borrow_t>;
  using order_t       = std::remove_cvref_t<decltype(v->order())>;
  auto storage        = [](auto const& bag, std::size_t bytes)
  { return kwk::__::make_storage<float, view_shape_t, view_stride_t, order_t>(bag, bytes); };

  auto borrowed = storage(kwk::options {kwk::__::pointer_option {data}}, 0);
  auto owned    = storage(kwk::options {kwk::__::deduce_allocator}, 16);

  static_assert(std::same_as<decltype(borrowed), kwk::storage_of_t<borrow_t>>);
  static_assert(std::same_as<decltype(owned), kwk::blob<kwk::stack_allocator<16, 4>>>);
  expect(borrowed.data() == v->storage().data());
  //! [make_storage]
}

void accessor_of_a_bag()
{
  //! [make_view_accessor]
  float data[ 4 ] = {};
  auto  v         = kwk::view(kwk::source = data, kwk::shape {4_c}, kwk::clamp, kwk::fortran_index);
  auto  plain     = kwk::__::make_view_accessor(kwk::options {kwk::shape {4_c}});
  auto  staged    = kwk::__::make_view_accessor(kwk::options {kwk::clamp, kwk::fortran_index});

  static_assert(std::same_as<decltype(plain), kwk::pipeline<kwk::__::affine_t>>);
  static_assert(std::same_as<decltype(staged), kwk::accessor_of_t<decltype(v)>>);
  //! [make_view_accessor]
}

void source_of_a_view_at_an_offset()
{
  //! [rebased_value_source]
  float data[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  t         = kwk::table(kwk::source = data, kwk::shape {2_c, 3_c});
  auto  option    = kwk::__::rebased_value_source<true>(t, 3);
  auto  row       = kwk::view(kwk::source = t, kwk::shape {1_c, 3_c}, kwk::offset = 3);

  static_assert(std::same_as<decltype(kwk::__::rebased_value_source<false>(t, 3)), kumi::tuple<>>);
  expect(kumi::get<0>(option).data() == t->storage().data() + 3 * sizeof(float));
  expect(row->storage().data() == kumi::get<0>(option).data());
  //! [rebased_value_source]
}

void first_slot_of_a_view_of_records()
{
  //! [first_slot]
  using record = kumi::tuple<double, double>;
  auto t       = kwk::table(kwk::shape {2_c, 4_c}, kwk::as<record>(), kwk::order::aosoa);
  auto row     = kwk::view(kwk::source = t, kwk::shape {1_c, 4_c}, kwk::offset = 4);

  static_assert(kwk::__::first_slot(t) == 0);
  expect(kwk::__::first_slot(row) == 4);
  //! [first_slot]
}

void bundle_of_a_view_at_an_offset()
{
  //! [rebased_product_bundle]
  using record = kumi::tuple<double, double>;
  auto t       = kwk::table(kwk::shape {2_c, 4_c}, kwk::as<record>(), kwk::order::aosoa);
  auto shifted = kumi::get<0>(kwk::__::rebased_product_bundle<true, false>(t, 4));

  static_assert(
      std::same_as<decltype(kwk::__::rebased_product_bundle<true, true>(t, 4)), kumi::tuple<>>);
  static_assert(t->topology().offset<0>() == 0 && t->topology().offset<1>() == 32);
  expect(shifted.offset<0>() == 64 && shifted.offset<1>() == 96);
  //! [rebased_product_bundle]
}

void region_of_a_view_over_a_collection()
{
  //! [carried_space]
  using record = kumi::tuple<int, double>;
  auto records = kwk::table(kwk::shape {4_c}, kwk::as<record>());
  auto scalars = kwk::table(kwk::shape {4_c}, kwk::as<float>());
  auto of_view = kwk::__::carried_space<false>(records, records.options());
  auto of_copy = kwk::__::carried_space<true>(records, records.options());
  auto of_none = kwk::__::carried_space<false>(scalars, scalars.options());
  using option = decltype(kwk::__::of_region = records->region());

  static_assert(std::same_as<decltype(of_view), kumi::tuple<option>>);
  static_assert(std::same_as<decltype(of_copy), kumi::tuple<>>);
  static_assert(std::same_as<decltype(of_none), kumi::tuple<>>);
  //! [carried_space]
}

void options_of_a_view_over_a_collection()
{
  //! [collection_transform]
  float data[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  t         = kwk::table(kwk::source = data, kwk::shape {2_c, 3_c});
  auto  user      = kwk::options {
      kwk::shape {3_c, 2_c}
  };
  auto merged = kwk::right_merge(t.options(), user);
  auto bag    = kwk::__::collection_transform(t, user, merged);
  auto v      = kwk::view(kwk::source = t, kwk::shape {3_c, 2_c});

  static_assert(decltype(merged)::contains(kwk::of_stride));
  static_assert(!decltype(bag)::contains(kwk::of_stride));
  static_assert(v->stride() == kwk::stride {2_c, 1_c});
  //! [collection_transform]
}

void checks_of_a_view_over_a_collection()
{
  //! [check_collection_init]
  float data[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  t         = kwk::table(kwk::source = data, kwk::shape {2_c, 3_c});
  auto  user      = kwk::options {
      kwk::shape {1_c, 3_c},
       kwk::offset = 3
  };
  auto bag = kwk::__::collection_transform(t, user, kwk::right_merge(t.options(), user));

  kwk::__::check_collection_init(t, user, bag);
  auto row = kwk::view(kwk::source = t, kwk::shape {1_c, 3_c}, kwk::offset = 3);
  expect(3 + row->cosize() <= t->cosize());
  //! [check_collection_init]
}

void window_of_a_view_of_records()
{
  //! [check_window]
  using record = kumi::tuple<double, double>;
  auto t       = kwk::table(kwk::shape {2_c, 4_c}, kwk::as<record>(), kwk::order::aosoa);
  auto shp     = kwk::shape {1_c, 4_c};

  kwk::__::check_window<decltype(t), false>(t, shp, kwk::to_stride(shp, t->order()), 4);
  auto row = kwk::view(kwk::source = t, shp, kwk::offset = 4);
  static_assert(static_cast<std::size_t>(get<0>(row->region().levels())) == 4);
  //! [check_window]
}

void finder_of_a_collection()
{
  //! [check_finder]
  struct modulo
  {
    using key_type   = int;
    using index_type = kwk::config::position_type;
    static constexpr auto name() noexcept { return kwk::str {"modulo"}; }
    constexpr index_type  resolve(int key) const noexcept
    {
      return static_cast<index_type>(key % 4);
    }
  };

  kwk::__::check_finder(kwk::__::associative_option<modulo> {}, kwk::shape {2_c});
  static_assert(modulo {}.resolve(7) == 3);
  //! [check_finder]

  //! [check_finder_lookup]
  constexpr std::array<char, 3> keys    = {'x', 'y', 'z'};
  constexpr auto                letters = kwk::associative(keys, 2);

  kwk::__::check_finder(letters, kwk::shape {3_c});
  static_assert(letters.resolve('z') == 2 && letters.resolve('q') == 2);
  //! [check_finder_lookup]
}

void bags_of_a_table_over_a_collection()
{
  //! [collection_table_of]
  auto twice = [](kwk::config::position_type k) { return 2 * k; };
  auto g     = kwk::generator(twice, kwk::shape {4_c});
  auto copy  = kwk::right_merge(g.options(), kwk::options {kwk::__::deduce_allocator});

  static_assert(kwk::__::collection_table_of<decltype(copy)>);
  static_assert(!kwk::__::collection_table_of<decltype(g.options())>);
  expect(kwk::table(kwk::source = g)[ 3 ] == 6);
  //! [collection_table_of]

  //! [function_backed_of]
  static_assert(kwk::__::function_backed_of<decltype(g.options())>);
  static_assert(!kwk::__::function_backed_of<decltype(copy)>);
  static_assert(!kwk::__::function_backed_of<decltype(kwk::options {kwk::shape {4_c}})>);
  //! [function_backed_of]
}

void sign_of_the_steps()
{
  //! [has_negative_step]
  static_assert(!kwk::__::has_negative_step(kwk::stride {3_c, 1_c}));
  static_assert(kwk::__::has_negative_step(kwk::stride {int(-1), 3_c}));
  //! [has_negative_step]
}

void cosize_of_a_stride()
{
  //! [embedding_cosize]
  constexpr std::int64_t huge = 5000000000000000000LL;
  constexpr auto wide = kwk::__::embedding_cosize(kwk::shape {2_c, 2_c}, kwk::stride {huge, huge});

  static_assert(kwk::__::embedding_cosize(kwk::shape {2_c, 3_c}, kwk::stride {5_c, 1_c}) == 8);
  static_assert(wide == std::numeric_limits<std::int64_t>::max());
  static_assert(kwk::__::embedding_cosize(kwk::shape {3, 0}, kwk::stride {huge, 1}) == 0);
  //! [embedding_cosize]

  //! [embedding_cosize_in_domain]
  static_assert(kwk::__::embedding_cosize_in_domain(8));
  static_assert(!kwk::__::embedding_cosize_in_domain(-1));
  static_assert(!kwk::__::embedding_cosize_in_domain(std::numeric_limits<std::int64_t>::max()));
  //! [embedding_cosize_in_domain]
}

void leaves_of_a_value()
{
  //! [flat_leaf_refs_of]
  using record = kumi::tuple<int, kumi::tuple<float, char>>;
  record value {
      1, {2.f, 'c'}
  };
  float scalar = 3.f;
  auto  leaves = kwk::__::flat_leaf_refs_of(value);
  auto  single = kwk::__::flat_leaf_refs_of(scalar);

  static_assert(std::same_as<decltype(leaves), kumi::tuple<int const&, float const&, char const&>>);
  static_assert(std::same_as<decltype(single), kumi::tuple<float const&>>);
  expect(&kumi::get<1>(leaves) == &kumi::get<0>(kumi::get<1>(value)));
  //! [flat_leaf_refs_of]
}

void leaves_of_the_fields()
{
  //! [field_leafs_of]
  int   xs[ 2 ] = {1, 2};
  float ys[ 2 ] = {3.f, 4.f};
  auto  fetch   = [ & ]<std::size_t I>() -> decltype(auto)
  {
    if constexpr(I == 0) return (xs[ 1 ]);
    else return (ys[ 1 ]);
  };
  auto leaves = kwk::__::field_leafs_of<2>(fetch);

  static_assert(std::same_as<decltype(leaves), kumi::tuple<int const&, float const&>>);
  expect(&kumi::get<1>(leaves) == &ys[ 1 ]);
  //! [field_leafs_of]
}

void fill_along_a_curve()
{
  //! [parametric_check]
  std::array<int, 16> values {};
  auto m = kwk::table(kwk::source = values, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);
  using bag_t = decltype(kwk::options {kwk::source = values, kwk::__::deduce_allocator});

  static_assert(kwk::accessor_of_t<decltype(m)>::parametric_sink);
  kwk::__::parametric_check<int, bag_t>(m->accessor(), m->shape(), m->stride(), m->order());
  expect(m->stride() == kwk::to_stride(m->shape(), m->order()));
  //! [parametric_check]
}

void fill_of_a_table()
{
  //! [flat_fill]
  int  data[ 6 ] = {1, 2, 3, 4, 5, 6};
  auto in        = kwk::view(kwk::source = data, kwk::shape {2_c, 3_c});
  auto out       = kwk::table(kwk::shape {2_c, 3_c}, kwk::as<int>(), kwk::stride {4_c, 1_c});

  kwk::__::flat_fill(out, in, out->stride());
  expect(out[ 1, 0 ] == 4);
  expect(&out[ 1, 0 ] == &kumi::get<0>(kwk::__::cell_refs(out, 4)));
  //! [flat_fill]
}

void pointer_of_a_source()
{
  //! [raw_pointer_of]
  using kwk::__::raw_pointer_of;
  using pointer_t  = kwk::__::pointer_option<float*>;
  using pointers_t = kwk::__::tuple_option<kumi::tuple<int*, float*>>;
  using list_t     = kwk::__::il_option<int>;

  static_assert(std::same_as<decltype(raw_pointer_of<pointer_t>())::type, float*>);
  static_assert(std::same_as<decltype(raw_pointer_of<pointers_t>())::type, void>);
  static_assert(std::same_as<decltype(raw_pointer_of<list_t>())::type, void>);
  //! [raw_pointer_of]
}

void region_of_a_collection()
{
  //! [region_part]
  using record     = kumi::tuple<int, double>;
  auto t           = kwk::table(kwk::shape {4_c}, kwk::as<record>());
  auto bag         = kwk::options {kwk::shape {4_c}};
  using order_t    = std::remove_cvref_t<decltype(t->order())>;

  auto levels_part = kwk::__::region_part<record, order_t>(bag, t->shape(), t->stride());
  auto nothing     = kwk::__::region_part<float, order_t>(bag, t->shape(), t->stride());

  static_assert(std::same_as<decltype(kumi::get<0>(levels_part)), decltype(t->region())>);
  static_assert(std::same_as<decltype(nothing), kumi::tuple<>>);
  //! [region_part]
}

void placement_of_a_view()
{
  //! [placement_part]
  std::array<int, 16> values {};
  auto m    = kwk::table(kwk::source = values, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);
  auto s    = m[ kwk::slicer {2, 4, 1}, kwk::slicer {1, 3, 1} ];

  auto part = kwk::__::placement_part(kwk::options {kwk::__::placed = s->placement()});
  auto none = kwk::__::placement_part(kwk::options {
      kwk::shape {2, 2}
  });

  static_assert(std::same_as<decltype(none), kumi::tuple<>>);
  expect(kumi::get<0>(part).start<0>() == 2 && kumi::get<0>(part).start<1>() == 1);
  //! [placement_part]
}

void constructor_of_a_new_table()
{
  //! [populate_t]
  auto t        = kwk::table(kwk::shape {4_c}, kwk::as<int>());
  using owner_t = decltype(t);
  auto    fill  = [](owner_t& c) { kwk::fill(c, 7); };

  owner_t u {kwk::__::populate_t {},
             fill,
             kwk::storage_of_t<owner_t> {},
             t->layout(),
             t->topology(),
             t->axes(),
             t->accessor(),
             t->kind(),
             t->order()};
  expect(u[ 2 ] == 7);
  //! [populate_t]
}

void leaves_of_a_cell()
{
  //! [cell_refs]
  using record = kumi::tuple<int, float>;
  auto t       = kwk::table(kwk::shape {4_c}, kwk::as<record>());
  auto leaves  = kwk::__::cell_refs(t, 2);

  static_assert(std::same_as<decltype(leaves), kumi::tuple<int&, float&>>);
  kumi::get<0>(leaves) = 7;
  expect(kumi::get<0>(t[ 2 ]) == 7);
  //! [cell_refs]
}

void walk_over_the_cells()
{
  //! [cell_stride]
  int                 data[ 3 ] = {1, 2, 3};
  std::array<char, 3> keys      = {'x', 'y', 'z'};
  auto                gapped = kwk::table(kwk::source = data, kwk::shape {3_c}, kwk::stride {2_c});
  auto                keyed =
      kwk::table(kwk::source = data, kwk::shape {3_c}, kwk::stride {2_c}, kwk::associative(keys));

  expect(kwk::__::cell_stride(gapped) == kwk::stride {2_c});
  expect(kwk::__::cell_stride(keyed) == kwk::stride {1_c});
  //! [cell_stride]

  //! [for_each_cell]
  auto                       t = kwk::table(kwk::shape {2_c, 3_c}, kwk::as<int>());
  std::array<std::size_t, 6> slots {};

  kwk::__::for_each_cell(t,
                         kwk::stride {4_c, 1_c},
                         [ & ](auto slot, auto i, auto j)
                         { slots[ static_cast<std::size_t>(3 * i + j) ] = slot; });
  expect(slots == std::array<std::size_t, 6> {0, 1, 2, 4, 5, 6});
  //! [for_each_cell]
}

void construction_of_the_cells()
{
  //! [build_cells]
  auto built = kwk::table(kwk::shape {2_c, 3_c}, kwk::as<int>());

  kwk::__::build_cells(built,
                       built->stride(),
                       [ & ](auto const& make, auto slot, auto i, auto j)
                       {
                         auto const value = static_cast<int>(10 * i + j);
                         kumi::for_each([ & ](auto& leaf) { make(leaf, value); },
                                        kwk::__::cell_refs(built, slot));
                       });
  expect(built[ 1, 2 ] == 12);
  //! [build_cells]

  //! [default_construct_cells]
  struct cell
  {
    int value = 7;
  };

  auto cells = kwk::table(kwk::shape {4_c}, kwk::as<cell>());
  expect(cells[ 2 ].value == 7);

  cells[ 2 ].value = 0;
  kwk::__::default_construct_cells(cells);
  expect(cells[ 2 ].value == 7);
  //! [default_construct_cells]
}

void destruction_of_the_cells()
{
  //! [destroy_cells]
  static int alive = 0;
  struct counted
  {
    counted() { ++alive; }
    counted(counted const&) { ++alive; }
    ~counted() { --alive; }
  };

  auto t = kwk::table(kwk::shape {4_c}, kwk::as<counted>());
  expect(alive == 4);

  kwk::__::destroy_cells(t);
  expect(alive == 0);
  kwk::__::default_construct_cells(t);
  expect(alive == 4);
  //! [destroy_cells]
}

void copy_of_the_cells()
{
  //! [construct_cells]
  int  data[ 6 ] = {1, 2, 3, 4, 5, 6};
  auto in        = kwk::table(kwk::source = data, kwk::shape {2_c, 3_c});
  auto out       = kwk::table(kwk::shape {2_c, 3_c}, kwk::as<int>());

  kwk::__::construct_cells(out, in);
  expect(out[ 0, 0 ] == 1 && out[ 1, 2 ] == 6);
  //! [construct_cells]

  //! [assign_cells]
  int  values[ 6 ] = {6, 5, 4, 3, 2, 1};
  int  zeros[ 6 ]  = {};
  auto from        = kwk::table(kwk::source = values, kwk::shape {2_c, 3_c});
  auto to          = kwk::table(kwk::source = zeros, kwk::shape {2_c, 3_c});

  kwk::__::assign_cells(to, from);
  expect(to[ 0, 0 ] == 6 && to[ 1, 2 ] == 1);
  //! [assign_cells]
}

void special_members_of_a_collection()
{
  //! [cell_lifetime]
  auto inline_table = kwk::table(kwk::shape {4_c}, kwk::as<float>());
  auto heap_table   = kwk::table(kwk::shape {4}, kwk::as<float>());
  using stack_life  = kwk::__::cell_lifetime<float, kwk::storage_of_t<decltype(inline_table)>>;
  using heap_life   = kwk::__::cell_lifetime<float, kwk::storage_of_t<decltype(heap_table)>>;

  static_assert(stack_life::owning && stack_life::stack && stack_life::default_copy);
  static_assert(heap_life::owning && !heap_life::stack && !heap_life::default_copy);
  static_assert(heap_life::default_move && !heap_life::destroy);
  static_assert(!std::is_trivially_copy_constructible_v<decltype(heap_table)>);
  //! [cell_lifetime]
}

void call_of_the_builder()
{
  //! [builder_call]
  std::vector<float> values(6);
  auto               plain  = kwk::options {kwk::source = values};
  auto               shaped = kwk::options {
      kwk::source = values, kwk::shape {2_c, 3_c}
  };
  auto whole = kwk::builder(plain);
  auto rows  = kwk::builder(shaped);

  expect(whole->shape() == kwk::shape {6});
  expect(rows->shape() == kwk::shape {2_c, 3_c});
  expect(rows->storage().data() == whole->storage().data());
  //! [builder_call]
}

void kind_of_a_bag()
{
  //! [fold_kind]
  using kwk::__::builder_t;
  using kwk::__::kind_option;
  auto to_float = [](kwk::config::position_type k) { return static_cast<float>(k); };

  auto named    = builder_t::fold_kind(kwk::options {kwk::as<int>()});
  auto computed = builder_t::fold_kind(kwk::options {kwk::callable = to_float});
  auto fallback = builder_t::fold_kind(kwk::options {kwk::shape {4_c}});

  static_assert(std::same_as<decltype(named), kind_option<int>>);
  static_assert(std::same_as<decltype(computed), kind_option<float>>);
  static_assert(std::same_as<decltype(fallback), kind_option<double>>);
  //! [fold_kind]
}

void shape_of_a_bag()
{
  //! [fold_shape]
  using kwk::__::builder_t;
  using record = kumi::tuple<int, int>;

  auto named   = builder_t::fold_shape(
      kwk::options {
          kwk::shape {2_c, 2_c}
  },
      kwk::as<int>());
  auto listed = builder_t::fold_shape(kwk::__::make_il_source({1, 2, 3, 4}), kwk::as<int>());
  auto fields = builder_t::fold_shape(
      kwk::__::make_il_source(std::initializer_list<std::initializer_list<int>> {
          {1, 2, 3},
          {4, 5, 6}
  }),
      kwk::as<record>());
  auto unset = builder_t::fold_shape(kwk::options {kwk::as<float>()}, kwk::as<float>());

  static_assert(std::same_as<decltype(named), decltype(kwk::shape {2_c, 2_c})>);
  expect(listed == kwk::shape {4});
  expect(fields == kwk::shape {3});
  expect(unset.size() == 0);
  //! [fold_shape]
}

void stride_of_a_bag()
{
  //! [fold_stride]
  using kwk::__::builder_t;
  auto shp       = kwk::shape {2_c, 3_c};
  auto order     = kwk::order::row_major;

  auto canonical = builder_t::fold_stride(kwk::options {shp}, kwk::as<float>(), shp, order);
  auto gapped    = builder_t::fold_stride(
      kwk::options {
          shp, kwk::stride {4_c, 1_c}
  },
      kwk::as<float>(),
      shp,
      order);

  expect(canonical == kwk::stride {3_c, 1_c});
  expect(gapped == kwk::stride {4_c, 1_c});
  //! [fold_stride]
}

void layout_values_of_a_bag()
{
  //! [derive_layout]
  using kwk::__::builder_t;
  auto bag = kwk::options {
      kwk::shape {2_c, 3_c},
       kwk::as<int>()
  };

  auto [ kind, shp, stride, order ] = builder_t::derive_layout(bag);

  static_assert(std::same_as<std::remove_cvref_t<decltype(kind)>, kwk::__::kind_option<int>>);
  static_assert(std::same_as<std::remove_cvref_t<decltype(order)>,
                             std::remove_cvref_t<decltype(kwk::order::row_major)>>);
  expect(shp == kwk::shape {2_c, 3_c});
  expect(stride == kwk::stride {3_c, 1_c});
  //! [derive_layout]
}

void storage_component_of_a_bag()
{
  //! [storage_part]
  float data[ 4 ]     = {};
  auto  twice         = [](kwk::config::position_type k) { return 2 * k; };
  auto  v             = kwk::view(kwk::source = data, kwk::shape {4_c});
  using borrow_t      = decltype(v);
  using view_shape_t  = kwk::shape_of_t<borrow_t>;
  using view_stride_t = kwk::stride_of_t<borrow_t>;
  using order_t       = std::remove_cvref_t<decltype(v->order())>;
  auto part           = [ & ](auto const& bag)
  {
    return kwk::__::storage_part<float, view_shape_t, view_stride_t, order_t>(
        bag, v->shape(), v->stride(), v->topology());
  };

  auto storage = part(kwk::options {kwk::__::pointer_option {data}});
  auto none    = part(kwk::options {kwk::callable = twice});

  static_assert(std::same_as<decltype(none), kumi::tuple<>>);
  expect(kumi::get<0>(storage).data() == v->storage().data());
  //! [storage_part]
}

void layout_components_of_a_bag()
{
  //! [layout_part]
  auto t        = kwk::table(kwk::shape {2_c, 3_c}, kwk::as<float>(), kwk::clamp);
  using owner_t = decltype(t);
  using order_t = std::remove_cvref_t<decltype(t->order())>;

  auto parts    = kwk::__::layout_part<float, kwk::shape_of_t<owner_t>, order_t>(
      kwk::options {kwk::clamp}, t->shape(), t->stride(), t->order());

  static_assert(std::same_as<std::remove_cvref_t<decltype(kumi::get<0>(parts))>,
                             std::remove_cvref_t<decltype(t->layout())>>);
  static_assert(std::same_as<std::remove_cvref_t<decltype(kumi::get<1>(parts))>,
                             std::remove_cvref_t<decltype(t->topology())>>);
  static_assert(std::same_as<std::remove_cvref_t<decltype(kumi::get<3>(parts))>,
                             kwk::accessor_of_t<owner_t>>);
  //! [layout_part]
}

void callable_component_of_a_bag()
{
  //! [generator_part]
  auto twice = [](kwk::config::position_type k) { return 2 * k; };
  auto g     = kwk::generator(twice, kwk::shape {4_c});
  auto copy  = kwk::right_merge(g.options(), kwk::options {kwk::__::deduce_allocator});

  auto part  = kwk::__::generator_part(kwk::options {kwk::callable = twice});

  static_assert(std::same_as<decltype(kwk::__::generator_part(copy)), kumi::tuple<>>);
  static_assert(std::same_as<decltype(kwk::__::generator_part(kwk::options {kwk::shape {4_c}})),
                             kumi::tuple<>>);
  expect(kumi::get<0>(part).generator()(3) == 6);
  //! [generator_part]
}

void assembly_of_a_collection()
{
  //! [make_collection]
  using kwk::__::builder_t;
  float data[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  pointer   = kwk::__::pointer_option {data};
  auto  bag       = kwk::options {
      pointer, kwk::as<float>(), kwk::shape {2_c, 3_c}
  };
  using view_of_data_t = decltype(kwk::view(kwk::source = &data[ 0 ], kwk::shape {2_c, 3_c}));

  auto [ kind, shp, stride, order ] = builder_t::derive_layout(bag);
  auto v                            = builder_t::make_collection(bag, kind, shp, stride, order);

  static_assert(std::same_as<decltype(v), view_of_data_t>);
  expect(&v[ 1, 2 ] == &data[ 5 ]);
  //! [make_collection]
}

void elements_of_a_new_table()
{
  //! [populate_region]
  int  data[ 6 ] = {1, 2, 3, 4, 5, 6};
  auto bag       = kwk::options {kwk::__::pointer_option {data}, kwk::__::deduce_allocator};
  auto out       = kwk::table(kwk::shape {2_c, 3_c}, kwk::as<int>(), kwk::stride {4_c, 1_c});
  using owner_t  = decltype(out);
  using order_t  = std::remove_cvref_t<decltype(out->order())>;

  kwk::__::populate_region<int, kwk::shape_of_t<owner_t>, kwk::stride_of_t<owner_t>, order_t>(
      bag, out->shape(), out->stride(), out->order(), out);
  expect(out[ 1, 0 ] == 4);
  expect(&out[ 1, 0 ] == &kumi::get<0>(kwk::__::cell_refs(out, 4)));
  //! [populate_region]
}

int main()
{
  class_of_the_builder();
  call_of_the_builder();
  kind_of_a_bag();
  shape_of_a_bag();
  stride_of_a_bag();
  layout_values_of_a_bag();
  storage_component_of_a_bag();
  layout_components_of_a_bag();
  callable_component_of_a_bag();
  assembly_of_a_collection();
  elements_of_a_new_table();
  shape_of_a_list_of_records();
  pointers_of_the_fields();
  size_of_a_record();
  region_inside_the_table();
  storage_of_a_bag();
  accessor_of_a_bag();
  source_of_a_view_at_an_offset();
  first_slot_of_a_view_of_records();
  bundle_of_a_view_at_an_offset();
  region_of_a_view_over_a_collection();
  options_of_a_view_over_a_collection();
  checks_of_a_view_over_a_collection();
  window_of_a_view_of_records();
  finder_of_a_collection();
  fill_of_a_table();
  pointer_of_a_source();
  bags_of_a_table_over_a_collection();
  sign_of_the_steps();
  cosize_of_a_stride();
  leaves_of_a_value();
  leaves_of_the_fields();
  fill_along_a_curve();
  region_of_a_collection();
  placement_of_a_view();
  constructor_of_a_new_table();
  leaves_of_a_cell();
  walk_over_the_cells();
  construction_of_the_cells();
  destruction_of_the_cells();
  copy_of_the_cells();
  special_members_of_a_collection();
  std::cout << "builder internals checked\n";
}
