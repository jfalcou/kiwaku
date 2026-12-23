//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/configuration.hpp>
#include <kiwaku/container/builder/source.hpp>
#include <kiwaku/container/builder/checks.hpp>
#include <kiwaku/memory/blob.hpp>
#include <kiwaku/utility/topology.hpp>
#include <kiwaku/settings/kind.hpp>
#include <kiwaku/settings/source.hpp>
#include <kiwaku/settings/allocator.hpp>

#include <cstddef>
#include <type_traits>
#include <utility>

namespace kwk::__
{
  template<typename E, typename Shp, typename Stride, typename Order>
  inline constexpr std::size_t static_region_bytes_v =
      kwk::region_bytes<E, Order>(Shp {}, Stride {});

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Checks whether a table built without `kwk::allocator` stores its region inside the
           collection

    The value is `true` when the shape and the stride are fully static and the region has at most
    `kwk::config::stack_limit()` bytes. `static_region_bytes_v` computes the region size in bytes
    with `kwk::region_bytes` at compile time. `make_storage` reads the trait to select the
    [storage](@ref kwk_dev_storage_selection) of such a table. When the trait is `true`, the
    storage is a blob with a `kwk::stack_allocator` of the region size, and otherwise a blob with
    `kwk::heap_allocator`.

    @tparam E the collection kind.
    @tparam Shp the shape type.
    @tparam Stride the stride type.
    @tparam Order the storage order type.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp inline_region_v
  **/
  //====================================================================================================================
  template<typename E, typename Shp, typename Stride, typename Order>
  inline constexpr bool inline_region_v = false;

  template<typename E,
           kwk::concepts::fully_static Shp,
           kwk::concepts::fully_static Stride,
           typename Order>
  inline constexpr bool inline_region_v<E, Shp, Stride, Order> =
      static_region_bytes_v<E, Shp, Stride, Order> <= kwk::config::stack_limit();

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Builds the storage of a memory-backed collection from its options

    `storage_part` calls the function for every collection that is not function-backed, with the
    number of bytes that `kwk::region_bytes` computes for a table and 0 for a view.

    A bag that owns its region gives a new blob. With `kwk::allocator`, the blob allocator is a
    default-constructed object of the option's allocator type, and a static shape with
    `kwk::allocator = kwk::heap` gives a region on the heap. Two `static_assert` fail for an
    allocator type that is not an empty class or not default-constructible, since an allocator is
    stateless. Without
    `kwk::allocator`, the blob allocator is:
      - a `kwk::stack_allocator` if the shape and the stride are static and the region has at
        most `kwk::config::stack_limit()` bytes.
      - `kwk::heap_allocator` otherwise.

    Any other bag gives a blob that borrows the pointer of its source, which is the pointer of the
    first field for a source with a pointer per field. The blob is writable if the pointee is not
    `const`, so a view over a `const` collection is read-only.

    The selection depends on the types alone: only the selected case is instantiated, and a view
    instantiates no allocator.

    @tparam E the collection kind.
    @tparam Shp the shape type.
    @tparam Stride the stride type.
    @tparam Order the storage order type.
    @param bag the options of a collection that is not function-backed.
    @param byte_size the number of bytes of an owned region.
    @return the blob.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp make_storage
  **/
  //====================================================================================================================
  template<typename E,
           kwk::concepts::shape  Shp,
           kwk::concepts::stride Stride,
           typename Order,
           typename Bag>
  constexpr auto make_storage(Bag const& bag, std::size_t byte_size)
  {
    constexpr bool owns_region = owns_region_of<Bag>;

    if constexpr(owns_region)
    {
      constexpr bool has_allocator =
          decltype(get<kwk::allocator>(std::declval<Bag const&>()))::has_value;
      if constexpr(has_allocator)
      {
        using A = std::remove_cvref_t<decltype(get<kwk::allocator>(bag).value)>::element_type;
        static_assert(std::is_empty_v<A>, "[KIWAKU] - an allocator is an empty class");
        static_assert(std::is_default_constructible_v<A>,
                      "[KIWAKU] - an allocator is default-constructible");
        return kwk::blob<A> {A {}, byte_size, __::kind_alignment_v<E>};
      }
      else
      {
        if constexpr(inline_region_v<E, Shp, Stride, Order>)
        {
          using A = kwk::stack_allocator<static_region_bytes_v<E, Shp, Stride, Order>,
                                         __::kind_alignment_v<E>>;
          return kwk::blob<A> {};
        }
        else
          return kwk::blob<kwk::heap_allocator> {
              kwk::heap_allocator {}, byte_size, __::kind_alignment_v<E>};
      }
    }
    else
    {
      auto const pointers = source_pointer(get<kwk::source>(bag).value);
      auto const borrowed = [ & ]<typename P>(P* p)
      {
        if constexpr(std::is_const_v<std::remove_pointer_t<P>>)
          return kwk::blob<kwk::shallow_blob<false>> {reinterpret_cast<std::byte const*>(p)};
        else return kwk::blob<kwk::shallow_blob<true>> {reinterpret_cast<std::byte*>(p)};
      };
      if constexpr(kumi::concepts::product_type<std::remove_cvref_t<decltype(pointers)>>)
        return borrowed(kumi::get<0>(pointers));
      else return borrowed(pointers);
    }
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Builds the storage of a collection, as a tuple that is empty for a function-backed
           collection

    `make_collection` calls the function and puts its result first in the component pack.

    A bag is function-backed when `function_backed_of` is `true` for it. The bag of a table built
    over a generator has `kwk::callable` and is not function-backed, since that table fills a
    region of its own from the callable.

    Any other bag gives the blob that `make_storage` builds from a byte size. That size is the
    result of `kwk::region_bytes` for an owned region, and 0 for a borrowed one.

    For a view of records, `check_pointer_source` checks a source with one pointer per field,
    and a `static_assert` requires `whole_record_v` for a source that is a pointer to records.

    @tparam Element the collection kind.
    @tparam Shapetype the shape type.
    @tparam Stridetype the stride type.
    @tparam Ordert the storage order type.
    @param bag the bag.
    @param shp the shape.
    @param stride the stride.
    @param bundle the topology of the collection, which `layout_part` computes.
    @return a tuple of the blob, or an empty tuple.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp storage_part
  **/
  //====================================================================================================================
  template<typename Element,
           typename Shapetype,
           typename Stridetype,
           typename Ordert,
           typename Bag,
           typename Shp,
           typename Stride,
           typename Bundle>
  constexpr auto storage_part(Bag const& bag, Shp const& shp, Stride const& stride, Bundle&& bundle)
  {
    constexpr bool owns_region     = owns_region_of<Bag>;
    constexpr bool function_backed = function_backed_of<Bag>;

    if constexpr(function_backed) return kumi::tuple<> {};
    else
    {
      if constexpr(!owns_region && kumi::concepts::product_type<Element>)
        get<kwk::source>(bag).transform(
            [ & ](auto const& s)
            {
              auto const pointers = source_pointer(s);
              if constexpr(kumi::concepts::product_type<std::remove_cvref_t<decltype(pointers)>>)
                check_pointer_source(bundle, pointers);
              else if constexpr(std::is_same_v<std::remove_cv_t<std::remove_pointer_t<
                                                   std::remove_cvref_t<decltype(pointers)>>>,
                                               std::remove_cv_t<Element>>)
                static_assert(whole_record_v<std::remove_cv_t<Element>, Ordert>,
                              "[KIWAKU] - an AoS view of an array of records requires records "
                              "made of their fields and padding alone");
              return s;
            });

      auto const byte_size =
          owns_region ? kwk::region_bytes<Element, Ordert>(shp, stride) : std::size_t {0};
      return kumi::tuple {make_storage<Element, Shapetype, Stridetype, Ordert>(bag, byte_size)};
    }
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Derives the `region_t` component of a collection, which describes the block levels
           of its region

    `make_collection` calls the function and puts its result in the component pack, after
    the storage.

    A bag with the `of_region` option gives the `region_t` of that option. `carried_space` adds
    the option for a view over a collection. The slice of a table read along a curve is built
    with the option, which names a region whose extents are the table's shape. Without the
    option, a collection of records has the block levels that `make_levels` computes from its
    storage order, shape, and stride. A scalar collection without the option has no `region_t`.

    @tparam Element the collection kind.
    @tparam Ordert the storage order type.
    @param bag the options.
    @param shp the shape.
    @param stride the stride.
    @return a tuple of the region, or an empty tuple.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp region_part
  **/
  //====================================================================================================================
  template<typename Element, typename Ordert, typename Bag, typename Shp, typename Stride>
  constexpr auto region_part(Bag const& bag, Shp const& shp, Stride const& stride)
  {
    constexpr bool product = kumi::concepts::product_type<Element>;
    if constexpr(decltype(get<__::of_region>(bag))::has_value)
      return kumi::tuple {get<__::of_region>(bag).value};
    else if constexpr(!product) return kumi::tuple<> {};
    else
    {
      using interleaving_t = typename __::interleaving_of<Ordert>::type;
      return kumi::tuple {
          __::region_t {__::make_levels<Element, interleaving_t>(shp, stride), kumi::tuple<> {}}
      };
    }
  }
}
