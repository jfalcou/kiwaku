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

namespace kwk::concepts
{
  //====================================================================================================================
  /**
    @ingroup concepts
    @brief Concept specifying a type represents a compile-time static constant.

    A type `T` models `kwk::concepts::static_constant` if it holds a `value_type` alias and a
    static `value` member.

    ## Example types:
    + std::integral_constant<std::size_t,1>;
    + kwk::fixed<1>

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

    A type `T` models `kwk::concepts::arithmetic_constant` if it models `kwk::static_constant`
    whose inner member models either `std::integral` or `std::floating_point`.

    ## Example types:
    + std::integral_constant<std::size_t,1>;
    + std::integral<float, 3.f>;
    + kwk::fixed<1>;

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

    A type `T` models `kwk::concepts::arithmetic_value` if it models : `kwk::arithmetic_constant`
    or `std::integral` or `std::floating_point`.

    ## Example types:
    + std::integral_constant<std::size_t,1>;
    + std::integral<float, 3.f>;
    + kwk::fixed<1>;
    + float
    + int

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

    A type `T` models `kwk::concepts::integral_arithmetic_value` if it models :
    `kwk::static_constant` with inner type modeling `std::integral` or is simply models
    `std::integral`.

    ## Example types:
    + std::integral_constant<std::size_t,1>;
    + kwk::fixed<1>;
    + int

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

    A type `T` models `kwk::concepts::real_arithmetic_value` if it models :
    `kwk::static_constant` with inner type modeling `std::floating_point` or is simply a
    `std::floating_point` type.

    ## Example types:
    + std::integral_constant<float,3.f>;
    + kwk::fixed<1.5f>;
    + double
    + float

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
}

namespace kwk::concepts
{
  //====================================================================================================================
  /**
    @ingroup concepts
    @brief Concept specifying a type represents a position in a space.

    A type `T` models `kwk::concepts::position` if it models : `kumi::product_type` whose flattened
    leaves are all arithmetic values **and are homogeneous** — every leaf is an integral value, or
    every leaf is a floating-point value. This is the natural domain for a coordinate passed to an
    interpolator or a proper function: it may index discretely (all integral) or interpolate
    fractionally (all floating), but never mixes the two.

    Static constants (e.g. `kwk::fixed<N>`) count through their conversion to an arithmetic value.

    ## Example types:
    + kumi::tuple<int, int, int>
    + kumi::tuple<double, double>
    + kumi::tuple<double, kumi::tuple<double, float>>   (nested, all floating)
    + kumi::tuple<int, float>                            (NOT a position : heterogeneous)

    @see @ref numeric-utility
  **/
  //====================================================================================================================
  template<typename T>
  concept position = kumi::concepts::product_type<T> &&
                     (kwk::__::integral_position<T> || kwk::__::real_position<T>);
}
