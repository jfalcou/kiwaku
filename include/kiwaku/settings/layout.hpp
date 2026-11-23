//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/utility/layout/storage_order.hpp>

namespace kwk
{
  //====================================================================================================================
  /**
    @defgroup settings-shape  Container Shape
    @ingroup settings
    @brief Components related to the shape of the container
  **/
  //====================================================================================================================
  namespace __
  {
    struct shape_id : kumi::identifier<shape_id>
    {
      template<kumi::concepts::product_type T> constexpr auto operator=(T&& t) const noexcept
      {
        return as_shape(KWK_FWD(t));
      }

      friend constexpr auto to_str(shape_id) { return kumi::str {"Shape"}; }
    };

    struct stride_id : kumi::identifier<stride_id>
    {
      template<kumi::concepts::product_type T> constexpr auto operator=(T&& t) const noexcept
      {
        return as_stride(KWK_FWD(t));
      }

      friend constexpr auto to_str(stride_id) { return kumi::str {"Stride"}; }
    };

    struct storage_order_id : kumi::identifier<storage_order_id>
    {
      template<storage_order_descriptor O>
      constexpr auto operator=(storage_order_option<O>) const noexcept
      {
        return storage_order_option<O> {};
      }

      template<typename Func>
        requires(std::is_empty_v<Func>)
      constexpr auto operator=(Func) const noexcept
      {
        return storage_order_option<Func {}> {};
      }

      friend constexpr auto to_str(storage_order_id) { return kumi::str {"Storage Order"}; }
    };

    struct layout_id : kumi::identifier<layout_id>
    {
      template<typename Layout> constexpr auto operator=(Layout&& l) const noexcept
      {
        return KWK_FWD(l);
      }

      friend constexpr auto to_str(layout_id) { return kumi::str {"Layout"}; }
    };
  }

  //====================================================================================================================
  /**
    @ingroup settings-shape
    @brief Setting for the shape of a KIWAKU container

    Assigns the position set of the container. A `kwk::shape` (a product of extents, static or
    dynamic) describes how many slots each dimension carries; it is the domain the accessor
    resolves positions over.

    ## Example:
    @include doc/layout.cpp
  **/
  //====================================================================================================================
  inline constexpr __::shape_id         of_shape {};

  //====================================================================================================================
  /**
    @ingroup settings-shape
    @brief Setting for the stride of a KIWAKU container

    Assigns the lattice embedding that maps a position to a flat element offset. Omit it to let
    the builder derive a canonical row-major (or the `storage_order`-selected) stride from the
    shape.

    ## Example:
    @include doc/layout.cpp
  **/
  //====================================================================================================================
  inline constexpr __::stride_id        of_stride {};

  //====================================================================================================================
  /**
    @ingroup settings-shape
    @brief Setting for the storage order of a KIWAKU container

    Selects the canonical stride generator for the derived layout: `kwk::row_major_order`,
    `kwk::col_major_order`, or a custom permutation function.

    ## Example:
    @include doc/layout.cpp
  **/
  //====================================================================================================================
  inline constexpr __::storage_order_id storage_order {};
}
