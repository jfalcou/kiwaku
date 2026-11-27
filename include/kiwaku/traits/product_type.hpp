//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/detail/detail.hpp>

#include <cstddef>
#include <utility>

namespace kwk
{
  //====================================================================================================================
  /**
    @ingroup traits
    @brief Number of leaves of a (possibly nested) product type

    `kwk::nested_size_v<T>` is the number of leaves of the product type `T` once fully flattened
  : the flat arity of `T`. A flat product has as many leaves as elements; a nested product has one
  per recursively terminal element. `0` for a non-product type.

    ## Example types:
    + kumi::tuple<int, int, int> (3 leaves)
    + kumi::tuple<int, kumi::tuple<int, int>> (3 leaves)

    ## Example:
    @include doc/traits.cpp
  **/
  //====================================================================================================================
  template<typename T> inline constexpr std::size_t nested_size_v = 0;

  template<kumi::concepts::product_type T>
  inline constexpr std::size_t nested_size_v<T> = kumi::size_v<kumi::result::flatten_all_t<T>>;

  namespace __
  {
    // Whether a product type carries at least one element that is itself a product (an inner
    // group). The empty sequence is specialized explicitly : the fold below is a no-operand fold
    // for zero elements, which is ill-formed for `||`.
    template<typename T, typename Seq> inline constexpr bool nested             = false;

    template<typename T> inline constexpr bool nested<T, std::index_sequence<>> = false;

    template<typename T, std::size_t... I>
    inline constexpr bool nested<T, std::index_sequence<I...>> =
        (kumi::concepts::product_type<kumi::element_t<I, T>> || ...);
  }

  //====================================================================================================================
  /**
    @ingroup traits
    @brief Whether a product type denotes a nested (inner-grouped) space

    `kwk::is_nested_product_type_v<T>` is `true` when `T` is a `kumi::concepts::product_type`
    having an element that is itself a product — an inner group : `shape{4_c, 4_c, shape{2_c,
    2_c}}` is a 4x4 outer structure of 2x2 inner blocks. A product with no extents, or with no
    product element (a plain multidimensional flat shape), is not nested. `void` and
    non-product types are never nested.

    ## Example types:
    + kwk::shape{2_c, kwk::shape{3_c, 4_c}} (nested)
    + kwk::shape{2_c, 3_c} (flat)

    ## Example:
    @include doc/traits.cpp
  **/
  //====================================================================================================================
  template<typename T> inline constexpr bool is_nested_product_type_v = false;

  template<kumi::concepts::product_type T>
  inline constexpr bool is_nested_product_type_v<T> =
      __::nested<T, std::make_index_sequence<kumi::size_v<T>>>;
}
