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
#include <kiwaku/traits/dimension.hpp>
#include <kiwaku/utility/accessor/boundaries/window.hpp>

namespace kwk
{
  namespace __
  {
    //==================================================================================================================
    // The halo rule, one leaf : the pass-through interval [ -n, s-1+n ] of an axis (extent s,
    // ghost width n) maps every index to itself; anything beyond it clamps onto the nearest
    // halo edge. `extend<0>` reduces this to plain clamp.
    constexpr kwk::config::index_type halo_clamp(kwk::config::index_type tp,
                                                 kwk::config::index_type sp,
                                                 kwk::config::index_type n) noexcept
    {
      return tp < -n ? -n : (tp >= sp + n ? sp - 1 + n : tp);
    }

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
  }

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Ghost-halo boundary condition : a ghost halo on each side of every dimension.

    Widens the valid index interval to `[-N, extent-1+N]`, passing halo indices through
    unchanged and clamping anything beyond onto the nearest halo edge — the rule for views
    that live inside an enclosing buffer carrying the halo. `extend<0>` is exactly `clamp`.

    The ghost widths follow the shape/stride pattern : each one may be static (a compile-time
    value, `extend<2, 1>`) or dynamic (`kwk::_`, set at runtime through `extend_t {2, 1}`), and a
    rule instance may mix the two. With a single width the halo is uniform : that one width
    applies to every dimension. With one width per axis, each dimension carries its own ghost
    count, matched one-for-one against the position's flat leaf count.
  **/
  //====================================================================================================================
  template<concepts::deep_extent auto... Ns> struct extend_t : __::as_sequence_t<Ns...>
  {
    using storage_type   = __::as_sequence_t<Ns...>;

    constexpr extend_t() = default;

    // Value constructor : the supplied widths must match the structure of `Ns` (a static width
    // must equal its compile-time value, a dynamic one must be convertible), so
    // `extend_t<2_c>{3}` is rejected the way `shape<5>{4}` is.
    template<concepts::extent... S>
      requires(sizeof...(S) == sizeof...(Ns) &&
               storage_type::template follow_mapping<kumi::tuple<S...>>())
    constexpr extend_t(S... s)
        : storage_type {s...}
    {
    }

    // The carrier, exposed to the kumi algorithms : extend_t itself is not a kumi product (the
    // derived type has no tuple_size), so they reach the stored widths through this base view.
    constexpr storage_type const& self() const { return static_cast<storage_type const&>(*this); }

    // The rule maps a (possibly nested) position onto its haloed form : each index leaf is
    // clamped into the halo interval [ -N_i, extent_i-1+N_i ] of its own axis, the width N_i
    // being read from the storage one leaf at a time. The uniform rule (a single width) walks the
    // position leaf-for-leaf against the shape through the shared zipped recursion — the exact
    // historical behaviour; the per-dimension rule reads the (flat) width that sits on the same
    // flat leaf, so the output is flat (the sink that follows always flattens anyway).
    // The arity contract (one width per flat leaf, or one broadcast width) is stated in the
    // requires clause, not the body : a mismatched call must be SFINAE-rejected, while the
    // equal-size requirement of kumi::map would make it a hard error in the body.
    template<kumi::concepts::product_type P, auto... shp>
      requires(sizeof...(Ns) == 1 ||
               sizeof...(Ns) == kumi::size_v<kumi::result::flatten_all_t<kwk::shape<shp...>>>)
    constexpr auto operator()(P&& p, kwk::shape<shp...> const& sh) const noexcept
    {
      if constexpr(sizeof...(Ns) == 1)
      {
        auto const n = static_cast<kwk::config::index_type>(get<0>(self()));
        return __::map_zipped(KWK_FWD(p),
                              sh,
                              [ n ](auto&& t, auto&& s)
                              {
                                return __::halo_clamp(static_cast<kwk::config::index_type>(t),
                                                      static_cast<kwk::config::index_type>(s),
                                                      n);
                              });
      }
      else
        return kumi::map(
            [](auto const& t, auto const& s, auto const& g)
            {
              return __::halo_clamp(static_cast<kwk::config::index_type>(t),
                                    static_cast<kwk::config::index_type>(s),
                                    static_cast<kwk::config::index_type>(g));
            },
            kumi::flatten_all(KWK_FWD(p)),
            kumi::flatten_all(sh),
            self());
    }

    // Identity window : the *widened* halo interval [ -N_i, E_i-1+N_i ] maps to itself; anything
    // beyond it (or short of it) clamps onto the nearest halo edge. So the domain region is the
    // extent grown by 2N_i on each flat axis i, shifted left by N_i — reported as a flat window
    // (a flat base, a flat unit-strided box), which every consumer flattens anyway.
    // The same SFINAE-able arity contract as `operator()` (stated here, not the body, for the
    // same reason).
    template<kwk::concepts::shape Shape>
      requires(sizeof...(Ns) == 1 ||
               sizeof...(Ns) == kumi::size_v<kumi::result::flatten_all_t<Shape>>)
    constexpr auto domain(Shape const& sh) const
    {
      if constexpr(sizeof...(Ns) == 1)
      {
        auto const n = static_cast<kwk::config::index_type>(get<0>(self()));
        return __::identity_window(
            sh,
            [ n ](auto) { return -n; },
            [ n ](auto e) { return static_cast<kwk::config::index_type>(e) + 2 * n; });
      }
      else
      {
        auto const g    = self();
        auto const flat = kumi::flatten_all(sh);
        auto const b    = __::map_zipped(
            flat, g, [](auto, auto n) { return -static_cast<kwk::config::index_type>(n); });
        auto const l = __::map_zipped(flat,
                                      g,
                                      [](auto e, auto n)
                                      {
                                        return static_cast<kwk::config::index_type>(e) +
                                               2 * static_cast<kwk::config::index_type>(n);
                                      });
        return __::make_window(b, l);
      }
    }
  };

  template<concepts::deep_extent... S>
  extend_t(S&&...) -> extend_t<__::as_dimension_v<std::unwrap_ref_decay_t<S>>...>;

  namespace __
  {
    // The domain-widening rules are *extensions* : each of them lets a position leave the base
    // cell without projecting it back. They claim the extension leaf role so a boundary option
    // wrapping them reads `is_extension_v`, and `is_boundary_v` lets the pipeline report their
    // widened window.
    template<concepts::deep_extent auto... Ns>
    inline constexpr bool                         is_extension_leaf_v<extend_t<Ns...>> = true;
    template<typename Rule> inline constexpr bool is_extension_leaf_v<halo_t<Rule>>    = true;
  }

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Ghost-halo boundary option : the `extend` rule with its widths set.

    The boundary stage of `kwk::extend<...>` — see `kwk::extend_t` for the rule itself.

    @tparam Ns the number of ghost cells on each side : one uniform width, or one width per axis.
  **/
  //====================================================================================================================
  template<concepts::deep_extent auto... Ns>
  inline constexpr auto                  extend = bounds<kwk::extend_t<Ns...>>();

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
  template<typename Rule> constexpr auto halo(Rule rule)
  {
    return kwk::__::boundary_option<kwk::__::halo_t<Rule>> {kwk::__::halo_t<Rule> {rule}};
  }
} // namespace kwk

// The value-fill boundaries land here as well : `kwk::constant` and `kwk::zero` are the
// restrictive value fills (zero = constant at 0), `kwk::extrapolate` the extending one. They wrap
// the pipeline instead of sitting in it, produce a value instead of an index, and force the view
// to be read-only. The family is implemented by the value-boundaries phase of the
// access-pipeline rework; this header reserves their location next to the domain extensions.
