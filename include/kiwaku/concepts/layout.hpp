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

namespace kwk
{
  namespace __
  {
    template<typename T>
    concept has_size = requires(T&& t) {
      { t.size() } -> std::convertible_to<std::size_t>;
    };

    template<typename T>
    concept has_cosize = requires(T&& t) {
      {
        t.cosize(std::declval<kumi::result::fill_t<kumi::size_v<T>, std::size_t>>())
      } -> std::convertible_to<std::size_t>;
    };

    template<typename T>
    concept has_ndim = requires {
      { std::remove_cvref_t<T>::ndim } -> std::convertible_to<std::size_t>;
    };

    template<typename T>
    concept layout_like = requires(T&& t) {
      t.shape();
      t.stride();
    };
  }

  namespace concepts
  {
    //====================================================================================================================
    /**
      @ingroup concepts
      @brief Concept specifying a type can be used as a shape.

      A product type with a static member `ndim` and a member `size()` that returns the number of
      elements, and without a member `cosize`, which a stride has.

      @see @ref layout-utility
    **/
    //====================================================================================================================
    template<typename T>
    concept shape = kumi::concepts::product_type<T> && kwk::__::has_ndim<T> &&
                    kwk::__::has_size<T> && !kwk::__::has_cosize<T>;

    //====================================================================================================================
    /**
      @ingroup concepts
      @brief Concept specifying a type can be used as a stride.

      A product type with a static member `ndim` and a member `cosize` that takes a shape and
      returns the number of slots that the shape spans under the stride.

      @see @ref layout-utility
    **/
    //====================================================================================================================
    template<typename T>
    concept stride =
        kumi::concepts::product_type<T> && kwk::__::has_ndim<T> && kwk::__::has_cosize<T>;

    //====================================================================================================================
    /**
      @ingroup concepts
      @brief Concept specifying a type can be used as a layout.

      A type with the members `shape()` and `stride()`, and with the seven binary operators `+`,
      `-`, `*`, `/`, `%`, `&&`, and `||` of the [layout algebra](@ref kwk_dev_layout_algebra),
      each of which returns a type with these two members.

      @see @ref layout-utility
    **/
    //====================================================================================================================
    template<typename T>
    concept layout = kwk::__::layout_like<T> && requires(T&& a, T&& b) {
      { a + b } -> kwk::__::layout_like;
      { a - b } -> kwk::__::layout_like;
      { a * b } -> kwk::__::layout_like;
      { a / b } -> kwk::__::layout_like;
      { a % b } -> kwk::__::layout_like;
      { a && b } -> kwk::__::layout_like;
      { a || b } -> kwk::__::layout_like;
    };
  }
}
