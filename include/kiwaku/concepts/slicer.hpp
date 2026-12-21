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

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Whether a type is a `kwk::slicer`, a `sub_slicer`, or an `index_slicer`

      The trait is true for the three slicer classes and false for any other type. The trait is
      also false for an integer type, although `kwk::to_slicer` converts an integer to a slicer.
      `kwk::to_slicer` returns a value of a slicer class unchanged, and `customized` requires the
      result of a `to_slicer` function to have a slicer class.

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
