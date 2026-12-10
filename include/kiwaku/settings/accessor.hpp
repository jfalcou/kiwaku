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

    // Pass-through : an assembled accessor is not re-foldable, so the option bag carries it
    // verbatim.
    struct accessor_id : kumi::identifier<accessor_id>
    {
      template<typename Accessor> constexpr auto operator=(Accessor&& a) const noexcept
      {
        return KIWAKU_FWD(a);
      }

      friend constexpr auto to_str(accessor_id) { return kwk::str {"Accessor"}; }
    };
    // Named `pipeline` (in `__`), not `kwk::pipeline` : the bare `pipeline` name is the
    // accessor's pipeline class type, and a namespace-scope constant would collide with it.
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

    `kwk::affine` : inner product of index and stride; `morton`/`hilbert` are space-filling orders.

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
  callable) accepts real positions snapped by the quantizer; unset, the space is integral-only.
  **/
  //================================================================================================
  inline constexpr __::continuous_id continuous {};

  //================================================================================================
  /**
    @ingroup settings
    @brief Associative (key) addressing setting for kwk::collection

    `kwk::finder = kwk::associative(keys, npos)` addresses the collection by key, not position.

    ## Example:
    @include doc/finder.cpp
  **/
  //================================================================================================
  inline constexpr __::finder_id     finder {};
}
