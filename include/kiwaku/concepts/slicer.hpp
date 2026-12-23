//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/concepts/value.hpp>
#include <kiwaku/traits/wildcard.hpp>
#include <kiwaku/utility/modifiers/to_slicer.hpp>

#include <kumi/kumi.hpp>

#include <cstddef>
#include <type_traits>
#include <utility>

namespace kwk::concepts
{
  //====================================================================================================================
  /**
    @ingroup concepts
    @brief Concept specifying a type can be used as a slicer.

    A type that `kwk::to_slicer` converts to a slicer, such as `kwk::extremum`, `kwk::slicer`,
    `kwk::fixed<1>`, or `int`.
  **/
  //====================================================================================================================
  template<typename T>
  concept slicer = requires(T const& t) { kwk::to_slicer(t); };
}

namespace kwk::__
{
  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_slicing
    @brief Checks whether a subscript is an index

    An index is an integral or floating-point value, or a constant of such a value. The wildcard is
    not an index, and neither is a type with its own `to_slicer` function. The slicing subscripts
    of layouts and collections require at least one argument that is not an index. The subscripts
    that read by indices require every argument to be one.

    When an index is passed together with a slicer, the subscript of a layout converts the index
    with `kwk::to_slicer`, which accepts integral indices alone. The subscript of a collection uses
    the `index_slicer` of the coordinate that its [accessor](@ref kwk_dev_accessor) computes.
    There, a subscript with a floating-point index compiles when the first stage of the accessor is
    [continuous](@ref kwk_dev_accessor_continuous). The same condition applies to a read at a
    floating-point position.

    @tparam T the subscript type.

    ## Example:
    @snippet{trimleft} doc/developer/slicing_internals.cpp is_index_v
  **/
  //====================================================================================================================
  template<typename T>
  inline constexpr bool is_index_v =
      kwk::concepts::arithmetic_value<T> && !is_wildcard_v<T> && !slicing::customized<T>;

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_slicing
    @brief Checks whether every coordinate of a position is an index

    The trait of a product type is the conjunction over its elements, at any depth, and the trait of
    any other type is `is_index_v`. The subscript of a collection that takes a position as one
    product type selects its exception specification by the trait. It has either the exception
    specification of an element read or the exception specification of a view construction.

    @tparam T the position type.

    ## Example:
    @snippet{trimleft} doc/developer/slicing_internals.cpp is_index_position_v
  **/
  //====================================================================================================================
  template<typename T> inline constexpr bool is_index_position_v = is_index_v<T>;
  template<kumi::concepts::product_type T>
  inline constexpr bool is_index_position_v<T> = []<std::size_t... I>(std::index_sequence<I...>)
  {
    return (... && is_index_position_v<std::remove_cvref_t<kumi::element_t<I, T>>>);
  }(std::make_index_sequence<kumi::size_v<T>> {});

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_slicing
    @brief Checks whether a call to `kwk::to_slicer` with an argument of the type is `noexcept`

    The trait is false for a type whose own `to_slicer` function is not `noexcept`, and for a type
    that `kwk::to_slicer` does not accept. The trait appears in the exception specifications of:
      - the slicing subscripts of a slicer, a layout, and a collection.
      - `kwk::reshape`, `kwk::restride`, and `kwk::origin`.

    @tparam T the type to convert.

    ## Example:
    @snippet{trimleft} doc/developer/slicing_internals.cpp is_nothrow_slicer_v
  **/
  //====================================================================================================================
  template<typename T>
  inline constexpr bool is_nothrow_slicer_v = std::is_nothrow_invocable_v<slicing::to_slicer_t, T>;
}
