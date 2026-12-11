//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/configuration.hpp>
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
    struct layout_id : kumi::identifier<layout_id>
    {
      template<typename Layout> constexpr auto operator=(Layout&& l) const noexcept
      {
        return KIWAKU_FWD(l);
      }

      friend constexpr auto to_str(layout_id) { return kwk::str {"Layout"}; }
    };

    // A `position_type` with `element_type` so it can sit in the option bag (as a field payload).
    struct offset_option
    {
      using element_type                 = kwk::config::position_type;

      constexpr offset_option() noexcept = default;
      constexpr offset_option(kwk::config::position_type v) noexcept
          : value(v)
      {
      }

      constexpr      operator kwk::config::position_type() const noexcept { return value; }

      constexpr bool operator==(offset_option const&) const noexcept = default;

      kwk::config::position_type value;
    };

    // Collection sources only : a byte region names no extent.
    struct offset_id : kumi::identifier<offset_id>
    {
      template<std::integral U> constexpr auto operator=(U v) const noexcept
      {
        return kumi::field<offset_id, offset_option> {
            offset_option {static_cast<kwk::config::position_type>(v)}};
      }

      friend constexpr auto to_str(offset_id) { return kwk::str {"Offset"}; }
    };
  }

  //====================================================================================================================
  /**
    @ingroup settings-shape
    @brief Setting for the shape of a KIWAKU container

    `kwk::shape` : a product of extents (static or dynamic) giving one slot count per dimension.

    ## Example:
    @include doc/layout.cpp
  **/
  //====================================================================================================================
  inline constexpr __::shape_id         of_shape {};

  //====================================================================================================================
  /**
    @ingroup settings-shape
    @brief Setting for the stride of a KIWAKU container

    A free (non-canonical) checked position-to-offset map; derived from the shape when omitted.

    ## Example:
    @include doc/layout.cpp
  **/
  //====================================================================================================================
  inline constexpr __::stride_id        of_stride {};

  //====================================================================================================================
  /**
    @ingroup settings-shape
    @brief Setting for the storage order of a KIWAKU container

    Selects the stride generator : `row_major`, `column_major`, or a custom permutation.

    ## Example:
    @include doc/layout.cpp
  **/
  //====================================================================================================================
  inline constexpr __::storage_order_id storage_order {};

  //====================================================================================================================
  /**
    @defgroup settings-offset  Container Offset
    @ingroup settings
    @brief The sub-view offset of a collection source
  **/
  //====================================================================================================================
  /**
    @ingroup settings
    @brief Sub-view offset setting for kwk::table and kwk::view

    `kwk::offset = n` anchors the view/table at flat element `n`; omitted, spans the whole region.

    ## Example:
    @include doc/layout.cpp
  **/
  //====================================================================================================================
  inline constexpr __::offset_id        offset {};
}
