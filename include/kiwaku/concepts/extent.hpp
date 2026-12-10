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
#include <kiwaku/traits/wildcard.hpp>
#include <kiwaku/concepts/value.hpp>

namespace kwk
{
  namespace concepts
  {
    //====================================================================================================================
    /**
      @ingroup concepts
      @brief Concept specifying a type represents an extent.

      An integral-valued `static_constant`, a plain integral, or the wildcard `kwk::_`.

      @see @ref layout-utility
    **/
    //====================================================================================================================
    template<typename T>
    concept extent = kwk::is_wildcard_v<std::remove_cvref_t<T>> || integral_arithmetic_value<T>;

    //====================================================================================================================
    /**
      @ingroup concepts
      @brief Concept specifying a type represents a dynamic (runtime) extent.

      The wildcard `kwk::_` or a plain integral (runtime value). Example types : `kwk::_`, `int`.

      @see @ref layout-utility
    **/
    //====================================================================================================================
    template<typename T>
    concept dynamic_extent =
        kwk::is_wildcard_v<std::remove_cvref_t<T>> || std::integral<std::remove_cvref_t<T>>;

    //====================================================================================================================
    /**
      @ingroup concepts
      @brief Concept specifying a type represents a static (compile-time) extent.

      An integral-valued `static_constant` ; the wildcard `kwk::_` is a dynamic extent, never a
    static one.

      @see @ref layout-utility
    **/
    //====================================================================================================================
    template<typename T>
    concept static_extent =
        static_constant<T> && std::integral<typename std::remove_cvref_t<T>::value_type> &&
        !kwk::is_wildcard_v<std::remove_cvref_t<T>>;
  }

  //====================================================================================================================
  /* Detail helpers : whether a type is an extent, or a (possibly nested) product of extents. */
  //====================================================================================================================
  namespace __
  {
    template<typename T> inline constexpr bool is_nested_extent_v = kwk::concepts::extent<T>;

    template<typename... Ts>
    using nested_extent = std::bool_constant<(is_nested_extent_v<Ts> && ...)>;

    template<kumi::concepts::non_empty_product_type T>
    inline constexpr bool is_nested_extent_v<T> =
        kumi::apply_traits_t<kwk::__::nested_extent, T>::value;
  }

  namespace concepts
  {
    //====================================================================================================================
    /**
      @ingroup concepts
      @brief Concept specifying a type represents a potentially nested extent.

      `kwk::extent` or a (possibly nested) product of extents.

      @see @ref layout-utility
    **/
    //====================================================================================================================
    template<typename T>
    concept deep_extent = kwk::__::is_nested_extent_v<T>;
  }
}
