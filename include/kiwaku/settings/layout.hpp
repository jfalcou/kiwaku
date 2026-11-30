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
      // Both parameters : the descriptor (a NTTP) and the splice rule (a type) — a single-NTTP
      // overload would silently stop matching a non-default-rule option (the penultimate splice).
      template<storage_order_descriptor O, typename R>
      constexpr auto operator=(storage_order_option<O, R>) const noexcept
      {
        return storage_order_option<O, R> {};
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

    // The value carried by `offset = n` (also via the sub-view factories). It is read as a
    // `position_type` through its conversion operator below, and masquerades as a proper `kwk`
    // option via `element_type` — the `maybe` monad `get<offset>(opts)` lifts the field's payload
    // into, and a bare `position_type` cannot sit in an option bag (the `base_index` precedent).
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

    // The sub-view offset : the flat element position the view / table starts at, in the
    // source's element units. A collection source only : a byte region (a raw pointer) names no
    // extent, so an offset over it is not expressible. The builder re-points the source at the
    // offset before deriving the sub-view / table (a product re-bases its per-leaf origins, a
    // uniform space re-points its data, a function-backed source re-bases its callable). The
    // value rides as a `kumi::field<offset_id, offset_option>`, the `offset_option` above being
    // the payload the `maybe` monad lifts.
    struct offset_id : kumi::identifier<offset_id>
    {
      template<std::integral U> constexpr auto operator=(U v) const noexcept
      {
        return kumi::field<offset_id, offset_option> {
            offset_option {static_cast<kwk::config::position_type>(v)}};
      }

      friend constexpr auto to_str(offset_id) { return kumi::str {"Offset"}; }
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

    Assigns the lattice embedding that maps a position to a flat element offset. It is a FREE
    embedding : it need not be the canonical stride of the shape (a gapped stride lays the
    positions out with room between them). Its invariants are enforced :
    - the stride must carry one step per shape dimension (a compile-time error otherwise) ;
    - its steps are non-negative counts of flat elements, and no two positions may share a
      slot (a compile-time error for a fully static stride, a runtime error otherwise) ;
    - its cosize over the shape must stay in the layout's size domain (a runtime error
      otherwise) — the 32-bit cosize the region and the reads run on ;
    - the stride's cosize over the shape must not run past the source's element extent (a
      runtime error otherwise) — for a borrowed view over a source that names one : the view's
      reads resolve positions straight into the source's bytes, so the span it borrows must
      fit.

    An owning table sizes its region by that cosize (a gapped stride owns the gapped span) and
    places each source element in its position's strided slot, so its source need only supply
    the shape's element count. Omit it to let the builder derive a canonical row-major (or the
    `storage_order`-selected) stride from the shape.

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

    `kwk::offset = n` anchors a view / table built from a *collection* source at flat element
    `n` of the source (the source's own element units, before the sub-view / table is defined
    from it) : the built space starts where element `n` starts, over the (possibly re-stated)
    shape and stride. A collection is the only source an offset applies to — a byte region names
    no element extent. Omitted (or `0`), the space spans the source's whole region.

    ## Example:
    @include doc/layout.cpp
  **/
  //====================================================================================================================
  inline constexpr __::offset_id        offset {};
}
