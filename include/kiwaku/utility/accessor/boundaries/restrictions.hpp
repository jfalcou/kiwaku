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
#include <kiwaku/utility/accessor/boundaries/window.hpp>

#include <cstdint>

namespace kwk
{
  namespace __
  {
    struct clamp_t
    {
      template<kumi::concepts::product_type P, auto... shp>
      static constexpr auto operator()(P&& p, kwk::shape<shp...> const& sh) noexcept
      {
        return __::map_zipped(KWK_FWD(p),
                              sh,
                              [](auto&& t, auto&& s)
                              {
                                auto tp = static_cast<kwk::config::index_type>(t);
                                auto sp = static_cast<kwk::config::index_type>(s);
                                // Valid indices span [0, sp-1] : clamp into that range.
                                return tp < 0 ? 0 : (tp >= sp ? sp - 1 : tp);
                              });
      }

      // Identity window : the whole base cell [0, E-1] maps to itself under clamp.
      template<auto... S> static constexpr auto domain(kwk::shape<S...> const& sh)
      {
        return __::identity_window(
            sh,
            [](auto) { return kwk::config::index_type {0}; },
            [](auto e) { return static_cast<kwk::config::index_type>(e); });
      }
    };

    struct wrap_t
    {
      template<kumi::concepts::product_type P, auto... shp>
      static constexpr auto operator()(P&& p, kwk::shape<shp...> const& sh) noexcept
      {
        return __::map_zipped(KWK_FWD(p),
                              sh,
                              [](auto&& t, auto&& s)
                              {
                                auto tp = static_cast<kwk::config::index_type>(t);
                                auto sp = static_cast<kwk::config::index_type>(s);
                                // Guard zero-extent before any modulo (tp % 0 is UB), then fold
                                // into [0, sp-1].
                                if(sp == 0) return kwk::config::index_type {0};
                                auto r = tp % sp;
                                return r < 0 ? (r + sp) : r;
                              });
      }

      // Identity window : the whole base cell [0, E-1] maps to itself under wrap.
      template<auto... S> static constexpr auto domain(kwk::shape<S...> const& sh)
      {
        return __::identity_window(
            sh,
            [](auto) { return kwk::config::index_type {0}; },
            [](auto e) { return static_cast<kwk::config::index_type>(e); });
      }
    };

    struct mirror_t
    {
      template<kumi::concepts::product_type P, auto... shp>
      static constexpr auto operator()(P&& p, kwk::shape<shp...> const& sh) noexcept
      {
        return __::map_zipped(KWK_FWD(p),
                              sh,
                              [](auto&& t, auto&& s)
                              {
                                auto tp = static_cast<kwk::config::index_type>(t);
                                auto sp = static_cast<kwk::config::index_type>(s);
                                // sp==1 mirrors onto the single index 0; sp==0 is an empty dim.
                                // Guard both before computing the period (period=2*(sp-1) would be
                                // 0 for sp==1 -> tp % 0 is UB). The period and the folded residue
                                // run in the widened signed domain : a legitimate extent of 2^30+1
                                // or more would overflow the narrow 2*(sp-1) product.
                                if(sp <= 1) return kwk::config::index_type {0};
                                auto const period = 2 * static_cast<std::int64_t>(sp - 1);
                                auto       x      = static_cast<std::int64_t>(tp) % period;
                                x                 = x < 0 ? x + period : x;
                                return static_cast<kwk::config::index_type>(x < sp ? x
                                                                                   : period - x);
                              });
      }

      // Identity window : the whole base cell [0, E-1] maps to itself under mirror.
      template<auto... S> static constexpr auto domain(kwk::shape<S...> const& sh)
      {
        return __::identity_window(
            sh,
            [](auto) { return kwk::config::index_type {0}; },
            [](auto e) { return static_cast<kwk::config::index_type>(e); });
      }
    };

    // The projection rules are *restrictions* : each of them constrains a position into the
    // base cell [0, E). They claim the restriction leaf role so a boundary option wrapping them
    // reads `is_restriction_v`, and `is_boundary_v` lets the pipeline report their window.
    template<> inline constexpr bool is_restriction_leaf_v<clamp_t>  = true;
    template<> inline constexpr bool is_restriction_leaf_v<wrap_t>   = true;
    template<> inline constexpr bool is_restriction_leaf_v<mirror_t> = true;
  }

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Restriction boundaries : how out-of-range logical positions reach the storage.

    A restriction boundary is a staged callable mapping every logical position onto a physical
    one before the traversal flattens it — the position stays inside the base cell. `clamp`
    projects into `[0, extent)`, `wrap` folds periodically, `mirror` reflects. (The
    domain-widening rules, `extend<N>` and `halo(rule)`, are *extensions* and live in
    boundaries/extensions.hpp.)

    ## Example:
    @include doc/boundary.cpp
  **/
  //====================================================================================================================
  inline constexpr auto clamp  = bounds<kwk::__::clamp_t>();

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Wrap (periodic) boundary : folds every index into `[0, extent)` by modulo.
  **/
  //====================================================================================================================
  inline constexpr auto wrap   = bounds<kwk::__::wrap_t>();

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Mirror boundary : reflects every index about `[0, extent)`.
  **/
  //====================================================================================================================
  inline constexpr auto mirror = bounds<kwk::__::mirror_t>();
} // namespace kwk
