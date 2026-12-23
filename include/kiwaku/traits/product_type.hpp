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
    template<typename T, typename Seq> inline constexpr bool nested = false;

    template<typename T, std::size_t... I>
    inline constexpr bool nested<T, std::index_sequence<I...>> =
        (kumi::concepts::product_type<kumi::element_t<I, T>> || ...);
  }

  //====================================================================================================================
  /**
    @ingroup traits
    @brief Is true when an element of a product type is itself a product type

    The trait is `false` for a type that is not a product type. The elements of a `kumi::record`
    are its field values.

    ## Example:
    @include doc/traits.cpp
  **/
  //====================================================================================================================
  template<typename T> inline constexpr bool is_nested_product_type_v = false;

  template<kumi::concepts::product_type T>
  inline constexpr bool is_nested_product_type_v<T> =
      __::nested<T, std::make_index_sequence<kumi::size_v<T>>>;

  template<kumi::concepts::record_type T>
  inline constexpr bool is_nested_product_type_v<T> =
      is_nested_product_type_v<kumi::result::values_of_t<T>>;

  namespace __
  {
    //================================================================================================================
    /**
      @ingroup kiwaku_developer_layout
      @brief Is true when a record has a field whose value is a product type

      A record without such a field is flat, and its
      [byte layout](@ref kwk_dev_record_trivialization) depends on its leaves alone: `unit` and
      `group_origin` compute it with `aligned_prefix` at every block level. For a
      [nested record](@ref kwk_dev_record_nested), the trait is one of the conditions of `pacing_v`,
      which is `true` when the block levels of a region follow the nesting of its record.

      The trait is defined as `kwk::is_nested_product_type_v<R>`, and is `false` for a type that is
      not a product type.

      @tparam R the kind to test.

      ## Example:
      @snippet{trimleft} doc/developer/layout_internals.cpp has_nested_element_v
    **/
    //================================================================================================================
    template<typename R>
    inline constexpr bool has_nested_element_v = kwk::is_nested_product_type_v<R>;
  }
}
