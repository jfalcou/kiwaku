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

      The sink is the one of a collection built without `kwk::traversal`. Its call operator takes
      a position with integral coordinates and a stride, and returns the slot: the sum of the
      products of each flattened coordinate by the flattened step of its axis, each factor
      converted to `kwk::config::position_type`. The sink never reads the shape.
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
