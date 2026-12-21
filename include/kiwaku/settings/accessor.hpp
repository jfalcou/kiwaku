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
    struct boundary_id : kumi::identifier<boundary_id>
    {
      template<typename T> constexpr auto operator=(boundary_option<T> const& cnst) const noexcept
      {
        return cnst;
      }

      friend constexpr auto to_str(boundary_id) { return kwk::str {"Boundary Conditions"}; }
    };

    // Re-exposes the base `operator=` : a derived copy/move assignment would otherwise hide it,
    // making `traversal = expr` copy the identifier.
    struct traversal_id : kumi::identifier<traversal_id>
    {
      template<typename T> constexpr auto operator=(T&& v) const noexcept
      {
        return kumi::identifier<traversal_id>::operator=(KIWAKU_FWD(v));
      }

      friend constexpr auto to_str(traversal_id) { return kwk::str {"Traversal"}; }
    };

    struct continuous_id : kumi::identifier<continuous_id>
    {
      template<typename T> constexpr auto operator=(T&& v) const noexcept
      {
        using V = std::remove_cvref_t<T>;
        if constexpr(kwk::is_continuous_v<V>)
          return kumi::identifier<continuous_id>::operator=(KIWAKU_FWD(v));
        else
          return kumi::identifier<continuous_id>::operator=(
              kwk::__::continuous_t<V> {KIWAKU_FWD(v)});
      }

      friend constexpr auto to_str(continuous_id) { return kwk::str {"Continuous"}; }
    };

    // Named `pipeline` (in `__`), not `kwk::pipeline` : the bare `pipeline` name is the
    // accessor's pipeline class type, and a namespace-scope constant would collide with it.
    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_accessor
      @brief Option that sets a collection's whole pipeline

      The [builder](@ref kwk_dev_builder) uses the `kwk::pipeline` given to this
      [option](@ref kwk_dev_builder_options) as the collection's accessor. Without the option,
      `make_view_accessor` assembles the accessor from the addressing options. The object has the
      type `accessor_id`, which identifies the option. Its `operator=` returns its argument
      unchanged, since a `kwk::pipeline` is its own option. The object is in `kwk::__` because the
      accessor class already has the name `kwk::pipeline`.

      A collection's member `options()` returns the options that a collection built over it starts
      from. They contain the collection's pipeline under this option. `kwk::get<I>` puts the
      pipeline under this option among a field view's options.

      Over a collection source, a pipeline given to this option replaces the source's pipeline.
      A builder call over a collection source does not compile with any of these options:
        - `kwk::boundary`.
        - `kwk::traversal`.
        - `kwk::continuous`.
        - `kwk::base_index`.
        - `kwk::callable`.
        - `kwk::finder`.

      ## Example:
      @snippet{trimleft} doc/developer/accessor_internals.cpp pipeline
    **/
    //==================================================================================================================
    inline constexpr accessor_id pipeline {};
  }

  //================================================================================================
  /**
    @ingroup settings
    @brief Boundary setting : `kwk::boundary = kwk::clamp`, `wrap`, `mirror`, or `extend<Ns...>`

    Folds out-of-range logical positions back onto physical ones (or into `extend`'s ghost halo).

    ## Example:
    @include doc/boundary.cpp
  **/
  //================================================================================================
  inline constexpr __::boundary_id   boundary {};

  //================================================================================================
  /**
    @ingroup settings
    @brief Traversal setting for kwk::table and kwk::view

    `kwk::affine` computes the slot as the inner product of the position and the stride, and
    `kwk::morton` and `kwk::hilbert` order the elements along a space-filling curve.

    ## Example:
    @include doc/coordinate.cpp
  **/
  //================================================================================================
  inline constexpr __::traversal_id  traversal {};

  //================================================================================================
  /**
    @ingroup settings
    @brief Continuous (real-coordinate) setting for kwk::table and kwk::view

    `kwk::continuous = kwk::floor` (or `ceil`/`round`/`nearest`, or any `(pos, shape) -> pos`
  callable that returns integral coordinates) accepts real positions snapped by the quantizer.
  Without it, a floating index does not compile, a key of a `kwk::finder` aside.
  **/
  //================================================================================================
  inline constexpr __::continuous_id continuous {};

  //================================================================================================
  /**
    @ingroup settings
    @brief Associative (key) addressing setting for kwk::collection

    `kwk::finder = kwk::associative(keys, fallback)` addresses the collection by key, not position.

    ## Example:
    @include doc/finder.cpp
  **/
  //================================================================================================
  inline constexpr __::finder_id     finder {};
}
