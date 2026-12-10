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
#include <kiwaku/detail/product_type.hpp>

#include <cstddef>
#include <utility>

namespace kwk
{
  //====================================================================================================================
  /**
    @ingroup traits
    @brief Number of leaves of a (possibly nested) product type

    Flat arity of `T` once flattened : one per terminal element, `0` for a non-product type.

    ## Example:
    @include doc/traits.cpp
  **/
  //====================================================================================================================
  template<typename T> inline constexpr std::size_t nested_size_v = 0;

  template<kumi::concepts::product_type T>
  inline constexpr std::size_t nested_size_v<T> = __::leaf_count_of<T>::value;

  namespace __
  {
    // Any element a product ; the empty sequence is specialized explicitly (a no-operand `||` fold
    // is ill-formed).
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

    `true` when some element is itself a product (an inner group); other types never are.

    ## Example:
    @include doc/traits.cpp
  **/
  //====================================================================================================================
  template<typename T> inline constexpr bool is_nested_product_type_v = false;

  template<kumi::concepts::product_type T>
  inline constexpr bool is_nested_product_type_v<T> =
      __::nested<T, std::make_index_sequence<kumi::size_v<T>>>;
}
