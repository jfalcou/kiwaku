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
    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_accessor
      @brief Rule of `kwk::clamp`, which maps each coordinate to the nearest index of its axis

      `kwk::clamp` is `kwk::bounds<clamp_t>()`, the boundary stage that a pipeline runs before its
      sink. The call operator maps a position whose nesting matches the shape. `domain` returns the
      window of the shape, which starts at 0 along every axis and has the extents of the shape.
      `is_restriction_leaf_v` is true for the class, and for `wrap_t` and `mirror_t`, which are the
      rules of `kwk::wrap` and `kwk::mirror`.

      ## Example:
      @snippet{trimleft} doc/developer/accessor_internals.cpp clamp_t
    **/
    //==================================================================================================================
    struct clamp_t
    {
      template<kumi::concepts::product_type P, auto... shp>
      static constexpr auto operator()(P&& p, kwk::shape<shp...> const& sh) noexcept
      {
        return __::map_zipped(KIWAKU_FWD(p),
                              sh,
                              [](auto&& t, auto&& s)
                              {
                                auto tp = static_cast<kwk::config::index_type>(t);
                                auto sp = static_cast<kwk::config::index_type>(s);
                                return tp < 0 ? 0 : (tp >= sp ? sp - 1 : tp);
                              });
      }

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
        return __::map_zipped(KIWAKU_FWD(p),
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
        return __::map_zipped(KIWAKU_FWD(p),
                              sh,
                              [](auto&& t, auto&& s)
                              {
                                auto tp = static_cast<kwk::config::index_type>(t);
                                auto sp = static_cast<kwk::config::index_type>(s);
                                // sp<=1 guards the % 0 period (`period = 2(sp-1)`) ; the fold runs
                                // in the widened signed domain.
                                if(sp <= 1) return kwk::config::index_type {0};
                                auto const period = 2 * static_cast<std::int64_t>(sp - 1);
                                auto       x      = static_cast<std::int64_t>(tp) % period;
                                x                 = x < 0 ? x + period : x;
                                return static_cast<kwk::config::index_type>(x < sp ? x
                                                                                   : period - x);
                              });
      }

      template<auto... S> static constexpr auto domain(kwk::shape<S...> const& sh)
      {
        return __::identity_window(
            sh,
            [](auto) { return kwk::config::index_type {0}; },
            [](auto e) { return static_cast<kwk::config::index_type>(e); });
      }
    };

    // The projection rules are *restrictions* : each constrains a position into `[0, E)` and
    // claims the restriction leaf role, so `is_boundary_v` reports their window.
    template<> inline constexpr bool is_restriction_leaf_v<clamp_t>  = true;
    template<> inline constexpr bool is_restriction_leaf_v<wrap_t>   = true;
    template<> inline constexpr bool is_restriction_leaf_v<mirror_t> = true;
  }

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Restriction boundaries : logical positions map onto physical ones inside the base cell.

    `clamp` projects into `[0, extent)`, `wrap` folds periodically, `mirror` reflects.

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
    @brief Boundary that reflects each coordinate about the first and the last index of its axis

    The reflection repeats neither the first nor the last index: over an extent of 4, the
    coordinates -1 and 4 give 1 and 2. An extent of 0 or 1 gives the coordinate 0.

    ## Example:
    @include doc/boundary.cpp
  **/
  //====================================================================================================================
  inline constexpr auto mirror = bounds<kwk::__::mirror_t>();
} // namespace kwk
