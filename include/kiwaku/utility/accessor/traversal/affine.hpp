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
#include <kiwaku/concepts/value.hpp>
#include <kiwaku/detail/detail.hpp>
#include <kiwaku/detail/product_type.hpp>
#include <kiwaku/traits/stage_traits.hpp>
#include <kiwaku/utility/layout/stride.hpp>

namespace kwk
{
  namespace __
  {
    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_accessor
      @brief The affine sink of a pipeline

      The sink is used by a collection built without `kwk::traversal`. Its call operator takes a
      position with integral coordinates and a stride, and returns the dot product of the
      flattened coordinates and the stride steps. The shape is never read. `kwk::affine` is the
      object of the class, and `kwk::is_traversal_v` is true for it.

      `kwk::pipeline::resolve` calls the sink with the coordinates that `kwk::pipeline::locate`
      returns, unless the pipeline contains this sink and a base alone, in which case the slot is
      computed without a call.

      Each factor is converted to `kwk::config::position_type` before the product. With the
      default `std::size_t`, a negative coordinate in a halo or a negative step gives the signed
      sum modulo \f$2^{64}\f$.

      ## Example:
      @snippet{trimleft} doc/developer/accessor_internals.cpp affine_t
    **/
    //==================================================================================================================
    struct affine_t
    {
      // The sink is its own value : it may travel in the option bag as the explicit
      // `kwk::traversal = kwk::affine` setting, where the maybe monad reads this identity.
      using element_type = affine_t;

      // `positioned_dot` widens to the flat leaf domain, seeded in `position_type` : no product
      // overflows the size domain.
      template<kumi::concepts::product_type P, auto... std>
        requires(__::integral_position<std::remove_cvref_t<P>>)
      static constexpr auto operator()(P&& p, kwk::stride<std...> const& sd) noexcept
      {
        return kwk::__::positioned_dot(KIWAKU_FWD(p), sd);
      }
    };

  }

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief The affine sink : a (possibly nested) position maps onto a flat element offset.

    The default, mandatory, last, unique sink : the inner product of flat indices and flat stride.

    ## Example:
    @include doc/boundary.cpp
  **/
  //====================================================================================================================
  inline constexpr __::affine_t    affine                            = {};

  // Role opt-in : the affine sink claims its stage role so a pipeline can validate (and compose)
  // it.
  template<> inline constexpr bool is_traversal_v<kwk::__::affine_t> = true;
} // namespace kwk
