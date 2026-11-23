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
#include <kiwaku/utility/accessor/recursion.hpp>
#include <kiwaku/utility/layout/stride.hpp>

namespace kwk
{
  namespace __
  {
    // The affine sink : maps a (possibly nested) position onto a flat element offset as the inner
    // product of indices with the (flattened) stride — the ordering shared by every grid. It is
    // the default sink of a pipeline.
    //
    // A shifted origin is never baked into the sink : the coordinate is already 0-based by the
    // time it reaches the sink (the leading `shifted_base` adapter translated it), so the sink
    // itself is always the plain 0-based dot product.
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

    // Leading coordinate adapter : translate a nested *logical* position toward the storage
    // origin by subtracting `Base` from every leaf index, preserving nesting so restriction stages
    // below still see shape-aligned tuples. Base 0 and scalar (plain flat offset) positions pass
    // through. The pair `(pos, shape) -> pos` stage signature is shared with every coordinate
    // adapter; the shape is unused. The shift is a pure origin change : it never alters what
    // `indexes` enumerates (the pipeline's domain walk skips non-boundary stages), so the stage
    // carries no `domain` of its own.
    template<std::size_t Base> struct shifted_base_t
    {
      template<typename P, typename Shape>
      static constexpr auto operator()(P&& p, Shape const&) noexcept
      {
        if constexpr(Base == 0 || !kumi::concepts::product_type<P>) return KWK_FWD(p);
        else
          return __::map_position(KWK_FWD(p),
                                  [](auto&& leaf)
                                  {
                                    return static_cast<kwk::config::index_type>(leaf) -
                                           static_cast<kwk::config::index_type>(Base);
                                  });
      }
    };

    // The origin shift a stage carries : the `shifted_base_t<N>` adapter's N (0 otherwise).
    // The pipeline folds at most one, so the sum over the stages is the shift.
    template<typename S> struct stage_shift
    {
      static constexpr std::size_t value = 0;
    };
    template<std::size_t N> struct stage_shift<shifted_base_t<N>>
    {
      static constexpr std::size_t value = N;
    };
    // The base origin of a pipeline : the sum of the shifts its stages carry — the
    // logical-to-physical translation a coordinate goes through before it reaches the sink.
    template<typename Stages> struct base_origin_of
    {
      static constexpr std::size_t value = 0;
    };
    template<typename H, typename... R> struct base_origin_of<kumi::tuple<H, R...>>
    {
      static constexpr std::size_t value =
          stage_shift<std::remove_cvref_t<H>>::value + base_origin_of<kumi::tuple<R...>>::value;
    };

  }

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief The affine sink : a (possibly nested) position maps onto a flat element offset.

    The default sink of an indexable pipeline : the inner product of the (flattened) index tuple
    with the (flattened) stride — the plain 0-based address shared by every grid. The sink is
    mandatory, sits last and stays unique in a pipeline; a shifted origin is supplied as the
    leading `kwk::shifted_base` adapter, never as a sink parameter.

    ## Example:
    @include doc/boundary.cpp
  **/
  //====================================================================================================================
  inline constexpr __::affine_t                                  affine                  = {};

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Base-shift coordinate adapter : subtracts `N` from every coordinate leaf.

    The leading logical-to-physical origin shift of a pipeline — a 1-based (fortran) indexing maps
    logical `n` onto physical `n - 1`. `kwk::shifted_base<0>` is the identity and is elided by the
    builder; a scalar (flat offset) position also passes through untouched.

    @tparam N the base subtracted from every coordinate leaf.
  **/
  //====================================================================================================================
  template<std::size_t N> inline constexpr __::shifted_base_t<N> shifted_base            = {};

  // Role opt-ins : the affine sink and the shifted_base adapter claim their stage role so a
  // pipeline can validate (and compose) them.
  template<> inline constexpr bool              is_traversal_v<kwk::__::affine_t>        = true;
  template<std::size_t N> inline constexpr bool is_adapter_v<kwk::__::shifted_base_t<N>> = true;
} // namespace kwk
