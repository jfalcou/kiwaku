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

namespace kwk
{
  namespace __
  {
    //==================================================================================================================
    /*
      extend_t<N> : the ghost-halo boundary condition. Unlike the restrictions (clamp projects into
      [0,sp-1], wrap folds periodically, mirror reflects), `extend` widens the *valid* index
      interval to [ -N, sp-1+N ] by N ghost cells on each side and passes an index inside that halo
      through unchanged, clamping anything beyond onto the nearest halo edge. The ghost indices
      therefore address the neighbour / halo region of an enclosing buffer (a view built on storage
      that actually carries the halo, possibly base-shifted) -- this is the categorical "glue a
      section to the sheaf across a boundary" made concrete. N == 0 degenerates exactly to clamp.
    */
    //==================================================================================================================
    template<std::ptrdiff_t N> struct extend_t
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
                                return tp < -N ? -N : (tp >= sp + N ? sp - 1 + N : tp);
                              });
      }

      // Identity window : the *widened* halo interval [-N, E-1+N] maps to itself; anything beyond
      // it (or short of it) clamps onto the nearest halo edge. So the domain region is the extent
      // grown by 2N on each axis, shifted left by N.
      template<auto... S> static constexpr auto domain(kwk::shape<S...> const& sh)
      {
        return __::identity_window(
            sh,
            [](auto) { return static_cast<kwk::config::index_type>(-N); },
            [](auto e)
            {
              return static_cast<kwk::config::index_type>(e) +
                     2 * static_cast<kwk::config::index_type>(N);
            });
      }
    };

    //==================================================================================================================
    /*
      halo_t<Rule> : the user-defined halo rule, the "define any gluing" escape hatch.
      `Rule` maps one index leaf together with its extent to an index :
          rule(index, extent) -> index
      and halo_t applies it component-wise over the (possibly nested) position, exactly like
      clamp/wrap/mirror. This is how a caller encodes an arbitrary ghost-cell stitching or boundary
      condition that none of the built-in rules express.
    */
    //==================================================================================================================
    template<typename Rule> struct halo_t
    {
      Rule rule {};

      template<kumi::concepts::product_type P, auto... shp>
      constexpr auto operator()(P&& p, kwk::shape<shp...> const& sh) const noexcept
      {
        return __::map_zipped(KWK_FWD(p),
                              sh,
                              [ & ](auto&& t, auto&& s)
                              { return static_cast<kwk::config::index_type>(rule(t, s)); });
      }

      // Identity window : a halo has no a-priori knowledge, so it reports the full extent as the
      // domain. A caller whose rule knows better may provide a *static constexpr*
      // `Rule::domain(shape)` and halo_t will preferentially report that.
      template<auto... S> static constexpr auto domain(kwk::shape<S...> const& sh)
      {
        if constexpr(requires { Rule::domain(sh); }) return Rule::domain(sh);
        else
          return __::identity_window(
              sh,
              [](auto) { return kwk::config::index_type {0}; },
              [](auto e) { return static_cast<kwk::config::index_type>(e); });
      }
    };

    // The domain-widening rules are *extensions* : each of them lets a position leave the base
    // cell without projecting it back. They claim the extension leaf role so a boundary option
    // wrapping them reads `is_extension_v`, and `is_boundary_v` lets the pipeline report their
    // widened window.
    template<std::ptrdiff_t N> inline constexpr bool is_extension_leaf_v<extend_t<N>>  = true;
    template<typename Rule> inline constexpr bool    is_extension_leaf_v<halo_t<Rule>> = true;
  }

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Ghost-halo boundary condition : N ghost cells on each side of every dimension.

    Widens the valid index interval to `[-N, extent-1+N]`, passing halo indices through
    unchanged and clamping anything beyond onto the nearest halo edge — the rule for views
    that live inside an enclosing buffer carrying the halo. `extend<0>` is exactly `clamp`.

    @tparam N the number of ghost cells on each side.
  **/
  //====================================================================================================================
  template<std::ptrdiff_t N> inline constexpr auto extend = bounds<kwk::__::extend_t<N>>();

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Wraps a caller-provided `(index, extent) -> index` map as a boundary condition.

    The escape hatch for any halo rule the built-ins (clamp/wrap/mirror/extend) do not express.
    `rule` is applied component-wise over the (possibly nested) position.

    @tparam Rule the `(index, extent) -> index` map type.
    @param rule the rule instance.
    @return the boundary option wrapping the halo rule.
  **/
  //====================================================================================================================
  template<typename Rule> constexpr auto           halo(Rule rule)
  {
    return kwk::__::boundary_option<kwk::__::halo_t<Rule>> {kwk::__::halo_t<Rule> {rule}};
  }
} // namespace kwk

// The value-fill boundaries land here as well : `kwk::constant` and `kwk::zero` are the
// restrictive value fills (zero = constant at 0), `kwk::extrapolate` the extending one. They wrap
// the pipeline instead of sitting in it, produce a value instead of an index, and force the view
// to be read-only. The family is implemented by the value-boundaries phase of the
// access-pipeline rework; this header reserves their location next to the domain extensions.
