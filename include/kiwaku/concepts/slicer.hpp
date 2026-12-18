//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/concepts/extremum.hpp>
#include <kiwaku/concepts/value.hpp>
#include <kiwaku/detail/detail.hpp>
#include <kiwaku/traits/wildcard.hpp>
#include <kiwaku/utility/numeric/fixed.hpp>

#include <kumi/kumi.hpp>

#include <concepts>
#include <cstddef>
#include <type_traits>
#include <utility>

namespace kwk
{
  template<typename Start, typename Stop, typename Step> struct slicer;

  namespace __
  {
    template<typename Outer, typename Inner> struct sub_slicer;
    template<typename Index> struct index_slicer;

    //! @ingroup kiwaku_developer_slicing
    //! @brief Whether a type is a `kwk::slicer`, a `sub_slicer`, or an `index_slicer`
    template<typename T> inline constexpr bool is_slicer_v = false;
    template<typename B, typename E, typename S>
    inline constexpr bool                                  is_slicer_v<kwk::slicer<B, E, S>> = true;
    template<typename O, typename I> inline constexpr bool is_slicer_v<sub_slicer<O, I>>     = true;
    template<typename T> inline constexpr bool             is_slicer_v<index_slicer<T>>      = true;
  }

  namespace __::slicing
  {
    //! @ingroup kiwaku_developer_slicing
    //! @brief Deleted function that restricts the call `to_slicer(t)` to argument-dependent lookup
    void to_slicer() = delete;

    //! @ingroup kiwaku_developer_slicing
    //! @brief Concept specifying a type has its own `to_slicer` function, which returns a slicer
    template<typename T>
    concept customized =
        requires(T const& t) { requires is_slicer_v<std::remove_cvref_t<decltype(to_slicer(t))>>; };

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief The type of the function object `kwk::to_slicer`

      The conversion of a type with its own `to_slicer` function is `noexcept` when that function
      is. Every other conversion is `noexcept`.
    **/
    //==================================================================================================================
    struct to_slicer_t
    {
      template<typename T>
        requires(is_slicer_v<T> || is_wildcard_v<T> ||
                 kwk::concepts::integral_arithmetic_value<T> ||
                 (kwk::concepts::extremum<T> && requires(T const& t) { t + fixed<1>; }) ||
                 customized<T>)
      constexpr auto operator()(T const& t) const noexcept(nothrow<T>())
      {
        if constexpr(is_slicer_v<T>) return t;
        else if constexpr(customized<T>) return to_slicer(t);
        else if constexpr(is_wildcard_v<T>) return slicer<T, T, constant<1>> {t, t, fixed<1>};
        else
        {
          auto const next = []([[maybe_unused]] T const& i)
          {
            if constexpr(kwk::concepts::static_constant<T>)
              return fixed<static_cast<kwk::config::index_type>(T::value) + 1>;
            else if constexpr(std::integral<T>) return static_cast<kwk::config::index_type>(i) + 1;
            else return i + fixed<1>;
          }(t);
          return slicer<T, std::remove_cv_t<decltype(next)>, constant<1>> {t, next, fixed<1>};
        }
      }

    private:
      template<typename T> static consteval bool nothrow() noexcept
      {
        if constexpr(!is_slicer_v<T> && customized<T>)
          return noexcept(to_slicer(std::declval<T const&>()));
        else return true;
      }
    };
  }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief Converts a value to the slicer it stands for

    | Value                           | Slicer                                  |
    |---------------------------------|-----------------------------------------|
    | a `kwk::slicer`                 | the value itself                        |
    | an integral value `i`           | `slicer {i, i + 1, 1}`, the index `i`   |
    | a `kwk::extremum` `e`           | `slicer {e, e + 1, 1}`, the index `e`   |
    | `kwk::_`                        | `slicer {_, _, 1}`, the whole dimension |

    A type of another library is a slicer when a function `to_slicer(t)`, found in the namespace of
    the type, returns a `kwk::slicer`.

    ## Example:
    @include doc/to_slicer.cpp
  **/
  //====================================================================================================================
  inline constexpr __::slicing::to_slicer_t to_slicer {};
}

namespace kwk::concepts
{
  //====================================================================================================================
  /**
    @ingroup concepts
    @brief Concept specifying a type can be used as a slicer.

    A type that `kwk::to_slicer` converts to a slicer.
    Example types : `kwk::extremum`, `kwk::slicer`, `kwk::fixed<1>`, `int`.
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
    @brief Whether a subscript is an index

    An index is an arithmetic value other than the wildcard, whose type has no `to_slicer` function
    of its own.
  **/
  //====================================================================================================================
  template<typename T>
  inline constexpr bool is_index_v =
      kwk::concepts::arithmetic_value<T> && !is_wildcard_v<T> && !slicing::customized<T>;

  //! @ingroup kiwaku_developer_slicing
  //! @brief Whether every coordinate of a position is an index
  template<typename T> inline constexpr bool is_index_position_v = is_index_v<T>;
  template<kumi::concepts::product_type T>
  inline constexpr bool is_index_position_v<T> = []<std::size_t... I>(std::index_sequence<I...>)
  {
    return (... && is_index_position_v<std::remove_cvref_t<kumi::element_t<I, T>>>);
  }(std::make_index_sequence<kumi::size_v<T>> {});

  //! @ingroup kiwaku_developer_slicing
  //! @brief Whether the conversion of a type by `kwk::to_slicer` is `noexcept`
  template<typename T>
  inline constexpr bool is_nothrow_slicer_v = std::is_nothrow_invocable_v<slicing::to_slicer_t, T>;
}
