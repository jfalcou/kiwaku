//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#include <kiwaku/kiwaku.hpp>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <type_traits>
#include <utility>

using namespace kwk::literals;

void expect(bool condition)
{
  if(!condition) std::exit(1);
}

void identifier_of_a_blob()
{
  //! [blob_id]
  using heap_backed = kwk::blob<kwk::heap_allocator>;
  using base_class  = kwk::__::self_property<heap_backed, kwk::__::blob_id, kwk::heap_allocator>;

  static_assert(std::is_base_of_v<base_class, heap_backed>);
  static_assert(std::same_as<base_class::identifier_type, kwk::__::blob_id>);
  static_assert(std::same_as<decltype(kwk::__::blob_type), kwk::__::blob_id const>);
  static_assert(to_str(kwk::__::blob_type) == kwk::str {"Blob"});

  static_assert(!kumi::concepts::field<heap_backed>);
  //! [blob_id]
}

void members_of_a_blob()
{
  //! [blob_t]
  float                              data[ 4 ] = {1, 2, 3, 4};
  auto*                              bytes     = reinterpret_cast<std::byte*>(data);

  kwk::blob<kwk::shallow_blob<true>> borrowed {bytes};
  kwk::blob<kwk::heap_allocator>     owned {kwk::heap, 4 * sizeof(float), alignof(float)};

  static_assert(sizeof(borrowed) == sizeof(kwk::shallow_blob<true>));
  static_assert(sizeof(owned) == sizeof(kwk::heap_blob));
  static_assert(!kwk::blob<kwk::shallow_blob<true>>::owning);
  static_assert(kwk::blob<kwk::heap_allocator>::owning);

  static_assert(std::is_copy_constructible_v<kwk::blob<kwk::shallow_blob<true>>>);
  static_assert(!std::is_copy_constructible_v<kwk::blob<kwk::heap_allocator>>);

  expect(borrowed.data() == bytes);
  expect(owned.data() != nullptr);
  //! [blob_t]
}

void backends_of_a_blob()
{
  //! [shallow_blob]
  float const              constants[ 2 ] = {1, 2};

  kwk::shallow_blob<false> reader {reinterpret_cast<std::byte const*>(constants)};
  kwk::shallow_blob<false> duplicate = reader;

  static_assert(std::same_as<decltype(reader.base_), std::byte const*>);
  static_assert(std::same_as<decltype(kwk::shallow_blob<>::base_), std::byte*>);
  static_assert(sizeof(kwk::shallow_blob<>) == sizeof(void*));
  expect(duplicate.get() == reader.get());
  //! [shallow_blob]

  //! [heap_blob]
  kwk::heap_blob giver {kwk::heap, 64, 16};
  kwk::heap_blob taker {std::move(giver)};

  static_assert(!std::is_copy_constructible_v<kwk::heap_blob>);
  static_assert(sizeof(kwk::heap_blob) == 2 * sizeof(void*));
  expect(giver.get() == nullptr);
  expect(taker.get() != nullptr);
  //! [heap_blob]

  //! [stack_blob]
  static_assert(sizeof(kwk::stack_blob<16>) == 16);
  static_assert(alignof(kwk::stack_blob<16>) == alignof(std::max_align_t));
  static_assert(sizeof(kwk::stack_blob<16, 64>) == 64);
  static_assert(sizeof(kwk::stack_blob<0, 1>) == 1);

  kwk::stack_blob<16> zeros {};
  expect(zeros.get() == reinterpret_cast<std::byte*>(&zeros));
  expect(zeros.get()[ 15 ] == std::byte {0});
  //! [stack_blob]
}

void allocators_of_a_blob()
{
  //! [allocator_concept]
  static_assert(kwk::concepts::allocator<kwk::heap_allocator>);
  static_assert(kwk::concepts::allocator<kwk::any_allocator>);
  static_assert(!kwk::concepts::allocator<kwk::stack_allocator<16>>);
  //! [allocator_concept]

  //! [heap]
  void* block = allocate(kwk::heap, 32, 8);

  static_assert(std::is_empty_v<kwk::heap_allocator>);
  expect(block != nullptr);
  deallocate(kwk::heap, block);
  //! [heap]

  //! [heap_allocate]
  void* wide = allocate(kwk::heap, 100, 256);

  expect(reinterpret_cast<std::uintptr_t>(wide) % 256 == 0);
  expect(allocate(kwk::heap, 0, 256) == nullptr);
  deallocate(kwk::heap, wide);
  //! [heap_allocate]

  //! [any_allocator]
  kwk::any_allocator erased {kwk::heap};
  kwk::any_allocator twin {std::as_const(erased)};
  void*              bytes = allocate(twin, 64, 16);

  expect(twin.get() != erased.get());
  expect(bytes != nullptr);
  deallocate(twin, bytes);
  //! [any_allocator]

  //! [stack]
  static_assert(std::same_as<decltype(kwk::stack<64, 8>), kwk::stack_allocator<64, 8> const>);
  static_assert(std::is_empty_v<kwk::stack_allocator<64, 8>>);
  static_assert(
      std::same_as<kwk::__::as_storage_t<kwk::stack_allocator<64, 8>>, kwk::stack_blob<64, 8>>);
  //! [stack]
}

void backend_of_a_blob()
{
  //! [as_storage]
  using kwk::__::as_storage;

  static_assert(std::same_as<decltype(as_storage<kwk::heap_allocator>), kwk::heap_blob>);
  static_assert(
      std::same_as<decltype(as_storage<kwk::stack_allocator<64, 8>>), kwk::stack_blob<64, 8>>);
  static_assert(
      std::same_as<decltype(as_storage<kwk::shallow_blob<false>>), kwk::shallow_blob<false>>);
  static_assert(std::same_as<decltype(as_storage<float*>), kwk::shallow_blob<true>>);
  //! [as_storage]

  //! [as_storage_t]
  float data[ 4 ] = {};
  auto  t         = kwk::table(kwk::shape {4}, kwk::as<float>());
  auto  v         = kwk::view(kwk::source = data, kwk::shape {4_c});

  static_assert(std::same_as<kwk::storage_of_t<decltype(t)>, kwk::blob<kwk::heap_allocator>>);
  static_assert(std::same_as<kwk::__::as_storage_t<kwk::heap_allocator>, kwk::heap_blob>);

  static_assert(std::same_as<kwk::storage_of_t<decltype(v)>, kwk::blob<kwk::shallow_blob<true>>>);
  static_assert(
      std::same_as<kwk::__::as_storage_t<kwk::shallow_blob<true>>, kwk::shallow_blob<true>>);
  //! [as_storage_t]
}

void ownership_of_a_blob()
{
  //! [owning_blob_v]
  float data[ 4 ] = {};
  auto  t         = kwk::table(kwk::shape {4}, kwk::as<float>());
  auto  v         = kwk::view(kwk::source = data, kwk::shape {4_c});

  static_assert(kwk::__::owning_blob_v<kwk::storage_of_t<decltype(t)>>);
  static_assert(!kwk::__::owning_blob_v<kwk::storage_of_t<decltype(v)>>);
  static_assert(!kwk::__::owning_blob_v<float*>);
  //! [owning_blob_v]
}

void region_inside_the_object()
{
  //! [stack_region_v]
  static_assert(kwk::__::stack_region_v<kwk::stack_blob<64, 8>>);
  static_assert(!kwk::__::stack_region_v<kwk::heap_blob>);
  static_assert(!kwk::__::stack_region_v<kwk::shallow_blob<true>>);
  //! [stack_region_v]

  //! [stack_blob_v]
  auto static_four  = kwk::table(kwk::shape {4_c}, kwk::as<float>());
  auto dynamic_four = kwk::table(kwk::shape {4}, kwk::as<float>());

  static_assert(kwk::__::stack_blob_v<kwk::storage_of_t<decltype(static_four)>>);
  static_assert(!kwk::__::stack_blob_v<kwk::storage_of_t<decltype(dynamic_four)>>);
  static_assert(sizeof(static_four) >= 4 * sizeof(float));
  //! [stack_blob_v]
}

void constness_of_the_leaves()
{
  //! [mutable_leaves_v]
  static_assert(kwk::__::mutable_leaves_v<float>);
  static_assert(!kwk::__::mutable_leaves_v<float const>);
  static_assert(kwk::__::mutable_leaves_v<kumi::tuple<int, float>>);
  static_assert(!kwk::__::mutable_leaves_v<kumi::tuple<int, float const>>);
  static_assert(!kwk::__::mutable_leaves_v<kumi::tuple<int, kumi::tuple<char, float const>>>);
  //! [mutable_leaves_v]

  //! [mutable_leaves_trait]
  static_assert(kwk::__::mutable_leaves_trait<int, float>::value);
  static_assert(!kwk::__::mutable_leaves_trait<int, float const>::value);
  //! [mutable_leaves_trait]

  //! [writable_cells]
  float       data[ 4 ]      = {};
  float const constants[ 4 ] = {};
  auto        t              = kwk::table(kwk::shape {4}, kwk::as<float>());
  auto        v              = kwk::view(kwk::source = data, kwk::shape {4_c});
  auto        c              = kwk::view(kwk::source = constants, kwk::shape {4_c});

  static_assert(kwk::__::writable_cells<decltype(t)>);
  static_assert(kwk::__::writable_cells<decltype(v)>);
  static_assert(!kwk::__::writable_cells<decltype(c)>);
  //! [writable_cells]
}

void positions_of_the_cells()
{
  //! [static_shape_v]
  auto static_matrix = kwk::table(kwk::shape {2_c, 3_c}, kwk::as<float>());
  auto mixed_matrix  = kwk::table(kwk::shape {2_c, 3}, kwk::as<float>());

  static_assert(kwk::__::static_shape_v<decltype(static_matrix)>);
  static_assert(!kwk::__::static_shape_v<decltype(mixed_matrix)>);
  //! [static_shape_v]

  //! [cell_position_t]
  static_assert(std::same_as<kwk::__::cell_position_t<0>, kwk::config::position_type>);
  static_assert(std::same_as<kwk::__::cell_position_t<7>, kwk::config::position_type>);
  //! [cell_position_t]

  //! [cell_sequence_t]
  auto matrix = kwk::table(kwk::shape {2_c, 3_c}, kwk::as<float>());
  auto folded = kwk::table(
      kwk::shape {
          kwk::shape {2_c, 3_c},
           4_c
  },
      kwk::as<float>());

  static_assert(
      std::same_as<kwk::__::cell_sequence_t<decltype(matrix)>, std::index_sequence<0, 1>>);
  static_assert(
      std::same_as<kwk::__::cell_sequence_t<decltype(folded)>, std::index_sequence<0, 1, 2>>);
  //! [cell_sequence_t]
}

void exceptions_of_a_write()
{
  //! [nothrow_cell_write_v]
  struct loud
  {
    loud& operator=(loud const&) noexcept(false) { return *this; }
  };

  auto floats = kwk::table(kwk::shape {2_c, 3_c}, kwk::as<float>());
  auto louds  = kwk::table(kwk::shape {2_c, 3_c}, kwk::as<loud>());

  static_assert(kwk::__::nothrow_cell_write_v<decltype(floats), float>);
  static_assert(!kwk::__::nothrow_cell_write_v<decltype(louds), loud>);
  //! [nothrow_cell_write_v]
}

void exceptions_of_a_copy()
{
  //! [nothrow_cell_copy_v]
  struct loud
  {
    loud& operator=(loud const&) noexcept(false) { return *this; }
  };

  using floats_t = decltype(kwk::table(kwk::shape {2_c, 3_c}, kwk::as<float>()));
  using louds_t  = decltype(kwk::table(kwk::shape {2_c, 3_c}, kwk::as<loud>()));

  static_assert(kwk::__::nothrow_cell_copy_v<floats_t, floats_t>);
  static_assert(!kwk::__::nothrow_cell_copy_v<louds_t, louds_t>);
  //! [nothrow_cell_copy_v]
}

void exceptions_of_a_record_write()
{
  //! [nothrow_leaf_assign_v]
  using int_float = kumi::tuple<int, float>;

  auto t          = kwk::table(kwk::shape {4_c}, kwk::as<int_float>());
  using cell_t    = decltype(t[ 0 ]);

  static_assert(kwk::__::nothrow_leaf_assign_v<decltype(t), decltype(t), cell_t, cell_t>);
  //! [nothrow_leaf_assign_v]
}

int main()
{
  identifier_of_a_blob();
  members_of_a_blob();
  backends_of_a_blob();
  allocators_of_a_blob();
  backend_of_a_blob();
  ownership_of_a_blob();
  region_inside_the_object();
  constness_of_the_leaves();
  positions_of_the_cells();
  exceptions_of_a_write();
  exceptions_of_a_copy();
  exceptions_of_a_record_write();
  std::cout << "storage internals checked\n";
}
