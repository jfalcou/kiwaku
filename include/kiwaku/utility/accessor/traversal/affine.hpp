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
#include <kiwaku/detail/detail.hpp>
#include <kiwaku/detail/product_type.hpp>
#include <kiwaku/traits/stage_traits.hpp>
#include <kiwaku/utility/layout/stride.hpp>

namespace kwk
{
  namespace __
  {
    // The affine sink : maps a (possibly nested) position onto a flat element offset as the inner
    // product of indices with the (flattened) stride — the ordering shared by every grid. It is
    // the default sink of a pipeline.
    //
    // A shifted origin is never baked into the sink either : the base is a property of the
    // pipeline's frame, and `resolve` folds it into the sink's constant (or applies it per leaf
    // before the first boundary) before the sink runs, so the sink itself is always the plain
    // 0-based dot product.
    struct affine_t
    {
      // The sink is its own value : it may travel in the option bag as the explicit
      // `kwk::traversal = kwk::affine` setting, where the maybe monad reads this identity.
      using element_type = affine_t;

      // Map a (possibly nested) position onto a flat element offset : both the position and
      // the stride widen to the flat leaf domain through the shared `positioned_dot` fold, so a
      // nested position reads uniformly as the flat `sum(index_leaf * stride_leaf)`. The
      // arithmetic runs seeded in `position_type` (the unsigned element-count domain) : a large
      // stride or a far position never overflows the 32-bit size domain before the pipeline's
      // final byte conversion, while a real leaf keeps its fractional value for the fold.
      template<kumi::concepts::product_type P, auto... std>
      static constexpr auto operator()(P&& p, kwk::stride<std...> const& sd) noexcept
      {
        return kwk::__::positioned_dot(KWK_FWD(p), sd);
      }
    };

  }

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief The affine sink : a (possibly nested) position maps onto a flat element offset.

    The default sink of an indexable pipeline : the inner product of the (flattened) index tuple
    with the (flattened) stride — the plain 0-based address shared by every grid. The sink is
    mandatory, sits last and stays unique in a pipeline. A shifted origin is the pipeline's base
    property (`kwk::base_index` in the container settings), folded into the sink's constant by
    `resolve` — never a sink parameter.

    ## Example:
    @include doc/boundary.cpp
  **/
  //====================================================================================================================
  inline constexpr __::affine_t    affine                            = {};

  // Role opt-in : the affine sink claims its stage role so a pipeline can validate (and compose)
  // it.
  template<> inline constexpr bool is_traversal_v<kwk::__::affine_t> = true;
} // namespace kwk
