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
#include <kiwaku/concepts/value.hpp>
#include <kiwaku/concepts/extent.hpp>

namespace kwk::concepts
{
  template<typename... Ts>
  using static_trait = std::bool_constant<(kwk::concepts::static_constant<Ts> && ...)>;

  template<typename... Ts>
  using dynamic_trait = std::bool_constant<(kwk::concepts::dynamic_extent<Ts> && ...)>;

  //====================================================================================================================
  /**
    @ingroup concepts
    @brief Concept checking that a product type only holds dynamic integral values.

    Product type whose every flattened member models `kwk::concepts::dynamic_extent`.

    @see @ref layout-utility
  **/
  //====================================================================================================================
  template<typename T>
  concept fully_dynamic =
      kumi::concepts::product_type<T> &&
      kumi::apply_traits_t<dynamic_trait, kumi::result::flatten_all_t<T>>::value;

  //====================================================================================================================
  /**
    @ingroup concepts
    @brief Concept checking that a product type only holds static integral values.

    Product type whose every flattened member models `kwk::concepts::static_constant`.

    @see @ref layout-utility
  **/
  //====================================================================================================================
  template<typename T>
  concept fully_static = kumi::concepts::product_type<T> &&
                         kumi::apply_traits_t<static_trait, kumi::result::flatten_all_t<T>>::value;
}
