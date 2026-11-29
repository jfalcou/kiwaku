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
#include <kiwaku/traits/stage_traits.hpp>
#include <kiwaku/utility/accessor/associative.hpp>
#include <kiwaku/utility/accessor/space.hpp>

#include <kumi/kumi.hpp>

#include <type_traits>

namespace kwk
{
  namespace __
  {
    // Boundary option identifier. Its custom `operator=` yields the boundary option itself (not a
    // field wrap) : the stage value *is* the bound rule, built once by
    // `kwk::boundary = kwk::clamp`, and the bag keeps it verbatim.
    struct boundary_id : kumi::identifier<boundary_id>
    {
      template<typename T> constexpr auto operator=(boundary_option<T> const& cnst) const noexcept
      {
        return cnst;
      }

      friend constexpr auto to_str(boundary_id) { return kumi::str {"Boundary Conditions"}; }
    };

    // The stage-carrying identifiers (traversal / continuous) bind a value through the default
    // kumi wrapping : `id = value` produces a `kumi::field<id, T>` the option bag's `get`
    // recovers. The base template `operator=` must be re-exposed at the derived scope — a derived
    // class's implicit copy/move assignment operators hide any base `operator=`, so without this
    // `kwk::traversal = kwk::affine` would fall back to copying the identifier itself.
    //
    // Traversal option identifier : `kwk::traversal = kwk::affine` (or a parametric
    // `kwk::morton` / `kwk::hilbert`) selects the terminal stage that flattens a
    // logical position onto a storage offset.
    struct traversal_id : kumi::identifier<traversal_id>
    {
      template<typename T> constexpr auto operator=(T&& v) const noexcept
      {
        return kumi::identifier<traversal_id>::operator=(KWK_FWD(v));
      }

      friend constexpr auto to_str(traversal_id) { return kumi::str {"Traversal"}; }
    };

    // Continuous option identifier : `kwk::continuous = kwk::floor` (or kwk::ceil / kwk::round /
    // kwk::nearest, or any `(pos, shape) -> pos` callable) marks a collection as accepting real
    // (fractional) coordinates. A built-in quantizer travels as the field payload; any other
    // callable is wrapped in the `kwk::__::continuous_t` carrier, which claims the continuous role.
    struct continuous_id : kumi::identifier<continuous_id>
    {
      template<typename T> constexpr auto operator=(T&& v) const noexcept
      {
        using V = std::remove_cvref_t<T>;
        if constexpr(kwk::is_continuous_v<V>)
          return kumi::identifier<continuous_id>::operator=(KWK_FWD(v));
        else
          return kumi::identifier<continuous_id>::operator=(kwk::__::continuous_t<V> {KWK_FWD(v)});
      }

      friend constexpr auto to_str(continuous_id) { return kumi::str {"Continuous"}; }
    };

    // Accessor option identifier. An assembled accessor is its own value : the pass-through
    // `operator=` (the `layout_id` pattern) lets the option bag carry one verbatim — a sub-view /
    // field view carries the parent's view, and the builder uses it directly instead of re-folding
    // the (not-recoverable) settings.
    struct accessor_id : kumi::identifier<accessor_id>
    {
      template<typename Accessor> constexpr auto operator=(Accessor&& a) const noexcept
      {
        return KWK_FWD(a);
      }

      friend constexpr auto to_str(accessor_id) { return kumi::str {"Accessor"}; }
    };
    // Named `pipeline` (not `accessor`) : `accessor` is a common local name, and a namespace-
    // scope constant would shadow it under -Wshadow. The value carried is the space's view.
    inline constexpr accessor_id pipeline {};
  }

  //================================================================================================
  /**
    @ingroup settings
    @brief Boundary setting for kwk::table and kwk::view

    Sets the position transform (boundary) of the view: `kwk::boundary = kwk::clamp` (or
    `kwk::wrap` / `kwk::mirror` / `kwk::extend<Ns...>`) maps a logical position onto a physical
    one before the traversal flattens it — out-of-range positions project back into the valid
    index range of each dimension (or, for `extend`, into its ghost halo, one width per axis).

    ## Example:
    @include doc/boundary.cpp
  **/
  //================================================================================================
  inline constexpr __::boundary_id   boundary {};

  //================================================================================================
  /**
    @ingroup settings
    @brief Traversal setting for kwk::table and kwk::view

    Sets the traversal of the view : the sink that flattens a logical position onto a storage
    offset. `kwk::traversal = kwk::morton` (or `kwk::hilbert`) orders the leaf coordinates along
    the space-filling curve of the collection's shape — a parametric sink that reads no stride;
    `kwk::traversal = kwk::affine` is the inner product of the (flattened) index tuple with the
    stride, the default addressing order of an indexable collection. A 1-based origin is supplied
    through `kwk::base_index = kwk::fortran_index`, the pipeline's base property — folded into
    the affine sink's constant, or applied per coordinate before the boundary.

    ## Example:
    @include doc/coordinate.cpp
  **/
  //================================================================================================
  inline constexpr __::traversal_id  traversal {};

  //================================================================================================
  /**
    @ingroup settings
    @brief Continuous (real-coordinate) setting for kwk::table and kwk::view

    `kwk::continuous = kwk::floor` (or `kwk::ceil` / `kwk::round` / `kwk::nearest`, or any
    `(pos, shape) -> pos` callable) marks the view as accepting real (fractional) positions :
    the quantizer sits at the front of the chain and snaps each real leaf back onto the lattice
    before the boundary and the sink see it. Without the setting the space is the implicit
    finite one — integral positions only.
  **/
  //================================================================================================
  inline constexpr __::continuous_id continuous {};

  //================================================================================================
  /**
    @ingroup settings
    @brief Associative (key) addressing setting for kwk::collection

    Sets a finder as the space's addressing stage: `kwk::finder = kwk::associative(keys, npos)`
    makes the collection addressable by key rather than by position (an associative space). A
    finder resolves a key to a storage index; the collection's shell routes reads through the
    finder first (see kwk::concepts::associative_collection).

    ## Example:
    @include doc/finder.cpp
  **/
  //================================================================================================
  inline constexpr __::finder_id     finder {};
}
