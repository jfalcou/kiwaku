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

namespace kwk::concepts
{
  //====================================================================================================================
  /**
    @ingroup concepts
    @brief Concept specifying a type represents a compile-time static constant.

    Holds a `value_type` alias and a static `value` member.

    @see @ref numeric-utility
  **/
  //====================================================================================================================
  template<typename T>
  concept static_constant = requires(T) {
    { std::remove_cvref_t<T>::value };
    typename std::remove_cvref_t<T>::value_type;
  };

  //====================================================================================================================
  /**
    @ingroup concepts
    @brief Concept specifying a type represents a compile-time static arithmetic constant.

    A `static_constant` whose `value_type` is `std::integral` or `std::floating_point`.

    @see @ref numeric-utility
  **/
  //====================================================================================================================
  template<typename T>
  concept arithmetic_constant = static_constant<T> && requires(T) {
    requires std::integral<typename std::remove_cvref_t<T>::value_type> ||
                 std::floating_point<typename std::remove_cvref_t<T>::value_type>;
  };

  //====================================================================================================================
  /**
    @ingroup concepts
    @brief Concept specifying a type represents an arithmetic value.

    An `arithmetic_constant`, a `std::integral` or a `std::floating_point`.

    @see @ref numeric-utility
  **/
  //====================================================================================================================
  template<typename T>
  concept arithmetic_value = arithmetic_constant<T> || std::integral<std::remove_cvref_t<T>> ||
                             std::floating_point<std::remove_cvref_t<T>>;

  //====================================================================================================================
  /**
    @ingroup concepts
    @brief Concept specifying a type represents an integral arithmetic value.

    An integral-valued `static_constant` or a plain `std::integral`.

    @see @ref numeric-utility
  **/
  //====================================================================================================================
  template<typename T>
  concept integral_arithmetic_value =
      (static_constant<T> && std::integral<typename std::remove_cvref_t<T>::value_type>) ||
      std::integral<std::remove_cvref_t<T>>;

  //====================================================================================================================
  /**
    @ingroup concepts
    @brief Concept specifying a type represents a floating-point arithmetic value.

    A floating-point-valued `static_constant` or a plain `std::floating_point`.

    @see @ref numeric-utility
  **/
  //====================================================================================================================
  template<typename T>
  concept real_arithmetic_value =
      (static_constant<T> && std::floating_point<typename std::remove_cvref_t<T>::value_type>) ||
      std::floating_point<std::remove_cvref_t<T>>;
}

//======================================================================================================================
/* Detail helpers : whether a (position) type is made of integral or floating leaves. */
//======================================================================================================================
namespace kwk::__
{
  template<typename T>
  inline constexpr bool integral_position = kwk::concepts::integral_arithmetic_value<T>;

  template<typename... Ts>
  using integral_position_t = std::bool_constant<(integral_position<Ts> && ...)>;

  template<kumi::concepts::product_type T>
  inline constexpr bool integral_position<T> = kumi::apply_traits_t<integral_position_t, T>::value;

  template<typename T>
  inline constexpr bool real_position            = kwk::concepts::real_arithmetic_value<T>;

  template<typename... Ts> using real_position_t = std::bool_constant<(real_position<Ts> && ...)>;

  template<kumi::concepts::product_type T>
  inline constexpr bool real_position<T> = kumi::apply_traits_t<real_position_t, T>::value;

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_slicing
    @brief True for a product type whose leaves are integral values, constants, or wildcards

    @tparam T the type to test.

    ## Example:
    @snippet{trimleft} doc/developer/slicing_internals.cpp subscript_position_v
  **/
  //====================================================================================================================
  template<typename T>
  inline constexpr bool subscript_position_v = integral_position<T> || kwk::is_wildcard_v<T>;

  template<typename... Ts>
  using subscript_leaves_t = std::bool_constant<(subscript_position_v<Ts> && ...)>;

  template<kumi::concepts::product_type T>
  inline constexpr bool subscript_position_v<T> =
      kumi::apply_traits_t<subscript_leaves_t, T>::value;
}

namespace kwk::concepts
{
  //====================================================================================================================
  /**
    @ingroup concepts
    @brief Concept specifying a type represents a position in a space.

    A product type whose flattened leaves are all integral or all floating, never a mix ; static
  constants count via their arithmetic conversion.

    @see @ref numeric-utility
  **/
  //====================================================================================================================
  template<typename T>
  concept position = kumi::concepts::product_type<T> &&
                     (kwk::__::integral_position<T> || kwk::__::real_position<T>);
}
