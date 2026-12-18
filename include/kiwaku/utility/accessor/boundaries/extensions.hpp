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
    // The halo rule, one leaf : indices within `[ -n, s-1+n ]` pass through, beyond clamps to the
    // nearest halo edge (`extend<0>` reduces this to plain clamp).
    constexpr kwk::config::index_type halo_clamp(kwk::config::index_type tp,
                                                 kwk::config::index_type sp,
                                                 kwk::config::index_type n) noexcept
    {
      return static_cast<kwk::config::index_type>(tp < -n ? -n : (tp >= sp + n ? sp - 1 + n : tp));
    }

    //==================================================================================================================
    // The user halo rule : `rule(index, extent) -> index`, applied component-wise like the built-in
    // boundaries.
    //==================================================================================================================
    template<typename Rule> struct halo_t
    {
      Rule rule {};

      template<kumi::concepts::product_type P, auto... shp>
      constexpr auto operator()(P&& p, kwk::shape<shp...> const& sh) const noexcept
      {
        return __::map_zipped(KIWAKU_FWD(p),
                              sh,
                              [ & ](auto&& t, auto&& s)
                              { return static_cast<kwk::config::index_type>(rule(t, s)); });
      }

      // Identity window : full extent by default, replaced via a *static constexpr*
      // `Rule::domain(shape)` when present.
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

    Widens the valid interval to `[-N, extent-1+N]`, clamping beyond onto the nearest halo edge ;
    widths may be static, dynamic, uniform, or one per axis.
  **/
  //====================================================================================================================
  template<concepts::deep_extent auto... Ns> struct extend_t : __::as_sequence_t<Ns...>
  {
    using storage_type   = __::as_sequence_t<Ns...>;

    constexpr extend_t() = default;

    // Value constructor : widths must match the structure of `Ns` (static equals its NTTP, dynamic
    // convertible), so `extend_t<2_c>{3}` is rejected like `shape<5>{4}`.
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

    // Each leaf clamps into its own halo interval [ -N_i, extent_i-1+N_i ] ; a mismatched arity is
    // SFINAE-rejected (the contract lives in the requires clause, not the body).
    template<kumi::concepts::product_type P, auto... shp>
      requires(sizeof...(Ns) == 1 ||
               sizeof...(Ns) == kumi::size_v<kumi::result::flatten_all_t<kwk::shape<shp...>>>)
    constexpr auto operator()(P&& p, kwk::shape<shp...> const& sh) const noexcept
    {
      if constexpr(sizeof...(Ns) == 1)
      {
        auto const n = static_cast<kwk::config::index_type>(get<0>(self()));
        return __::map_zipped(KIWAKU_FWD(p),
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
            kumi::flatten_all(KIWAKU_FWD(p)),
            kumi::flatten_all(sh),
            self());
    }

    // Identity window : the extent grown by 2N_i on each flat axis, shifted left by N_i (the same
    // SFINAE arity contract as `operator()`).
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
        auto const flat = kumi::to_tuple(kumi::flatten_all(sh));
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
  extend_t(S&&...) -> extend_t<as_dimension_v<std::unwrap_ref_decay_t<S>>...>;

  namespace __
  {
    // The widening rules are extensions : a position may leave the base cell (they claim the
    // extension leaf role).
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
