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

#include <concepts>
#include <type_traits>
#include <utility>

namespace kwk
{
  template<typename Start, typename Stop, typename Step> struct slicer;

  namespace __
  {
    template<typename Outer, typename Inner> struct sub_slicer;
    template<typename Index> struct index_slicer;

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief True for a `kwk::slicer`, a `sub_slicer`, or an `index_slicer`, and false for any other
             type

      @tparam T the type to test.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp is_slicer_v
    **/
    //==================================================================================================================
    template<typename T> inline constexpr bool is_slicer_v = false;
    template<typename B, typename E, typename S>
    inline constexpr bool                                  is_slicer_v<kwk::slicer<B, E, S>> = true;
    template<typename O, typename I> inline constexpr bool is_slicer_v<sub_slicer<O, I>>     = true;
    template<typename T> inline constexpr bool             is_slicer_v<index_slicer<T>>      = true;
  }

  namespace __::slicing
  {
    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Deleted function that restricts the call `to_slicer(t)` to argument-dependent lookup

      In the namespace `slicing`, the unqualified name `to_slicer` designates this function, which
      hides the function object `kwk::to_slicer`. A call whose name designates an object is not
      subject to argument-dependent lookup, whereas a call whose name designates a function is.
      `customized` and the call operator of `to_slicer_t` therefore find the `to_slicer` function
      declared in the namespace of the argument.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp to_slicer
    **/
    //==================================================================================================================
    void to_slicer() = delete;

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Concept specifying that a type has its own `to_slicer` function, which returns a slicer

      The function is found by argument-dependent lookup on a `T const&`. Its result is a
      `kwk::slicer`, a `sub_slicer`, or an `index_slicer`. `kwk::to_slicer` converts a value of the
      type by a call to that function. `is_index_v` is false for the type, and a subscript of that
      type is a slicer, even when the type models `kwk::concepts::arithmetic_value`.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp customized
    **/
    //==================================================================================================================
    template<typename T>
    concept customized =
        requires(T const& t) { requires is_slicer_v<std::remove_cvref_t<decltype(to_slicer(t))>>; };

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief The type of the function object `kwk::to_slicer`

      The call operator accepts five kinds of argument and returns:
        - for a `kwk::slicer`, a `sub_slicer`, or an `index_slicer`: the argument itself.
        - for a type that models `customized`: the result of its `to_slicer` function.
        - for the wildcard `kwk::_`: `kwk::slicer {_, _, 1_c}`, the whole dimension.
        - for an integral value `i`: `kwk::slicer {i, i + 1, 1_c}`, the index `i`.
        - for a `kwk::extremum` `e` to which `1_c` can be added: `kwk::slicer {e, e + 1_c, 1_c}`.

      `kwk::concepts::slicer` is modeled by the types that the call operator accepts. The slicing
      subscripts of a slicer and of a layout convert their arguments with the object. The slicing
      subscript of a collection replaces each index by an `index_slicer` and converts every other
      argument with the object. It then passes the results to the subscript of its layout. That
      subscript converts them again with the object, which returns each `index_slicer` unchanged.

      The conversion of a type with its own `to_slicer` function is `noexcept` when that function
      is. Every other conversion is `noexcept`.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp to_slicer_t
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

    | Value | Slicer |
    |-------|--------|
    | a `kwk::slicer`, `sub_slicer`, or `index_slicer` | the value itself |
    | an integral value `i` | `slicer {i, i + 1, 1_c}`, the index `i` |
    | a `kwk::extremum` `e` | `slicer {e, e + 1_c, 1_c}`, the index `e` |
    | `kwk::_` | `slicer {_, _, 1_c}`, the whole dimension |

    A type of another library is a slicer when a function `to_slicer(t)`, found in the namespace of
    the type, returns a `kwk::slicer`, a `kwk::__::sub_slicer`, or a `kwk::__::index_slicer`.

    ## Example:
    @include doc/to_slicer.cpp
  **/
  //====================================================================================================================
  inline constexpr __::slicing::to_slicer_t to_slicer {};
}
