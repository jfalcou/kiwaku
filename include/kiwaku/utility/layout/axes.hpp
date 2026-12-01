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
#include <kiwaku/concepts/layout.hpp>
#include <kiwaku/detail/abi.hpp>
#include <kiwaku/detail/product_type.hpp>
#include <kiwaku/detail/self_property.hpp>
#include <kiwaku/detail/type_traits.hpp>
#include <kiwaku/traits/shape.hpp>
#include <kiwaku/utility/layout/axis.hpp>
#include <kiwaku/utility/layout/storage_order.hpp>

#include <kumi/kumi.hpp>

#include <cstddef>
#include <tuple>
#include <type_traits>
#include <utility>

namespace kwk
{
  namespace __
  {
    // Identifier of the AXES option : a self-contained (state-less) value, carried verbatim by the
    // pass-through `operator=`.
    struct axes_id : kumi::identifier<axes_id>
    {
      template<typename T> constexpr auto operator=(T&& t) const noexcept { return KWK_FWD(t); }

      friend constexpr auto               to_str(axes_id) { return kumi::str {"Axes"}; }
    };

    // Named `axes`, not `layout` : a namespace-scope constant would shadow the common local name
    // under -Wshadow.
    inline constexpr axes_id axes {};

    //================================================================================================================
    // Byte-geometry primitives shared by the axes and the bundle's origins (the field axis' slot,
    // the record, the aligned-prefix fold).
    //================================================================================================================
    // Round `n` up to a multiple of `a` : `a` a power of two (every caller passes an `alignof`), `n
    // + a - 1` does not wrap.
    constexpr std::size_t    align_up(std::size_t n, std::size_t a) noexcept
    {
      return (n + a - 1) & ~(a - 1);
    }

    // Aligned sum of the leaves' sizes, `k` per leaf, up to leaf `I` ; `I == leaf_count` : the full
    // footprint rounded to the largest alignment.
    template<typename Record, std::size_t I>
    constexpr std::size_t aligned_prefix(kwk::config::position_type k) noexcept
    {
      using Leaves               = leaves_t<Record>;
      constexpr std::size_t N    = kumi::size_v<Leaves>;

      constexpr auto        dims = []<std::size_t... J>(std::index_sequence<J...>)
      {
        return kumi::tuple {
            std::pair<std::size_t, std::size_t> {sizeof(kumi::element_t<J, Leaves>),
                                                 alignof(kumi::element_t<J, Leaves>)}
              ...
        };
      }(std::make_index_sequence<N> {});

      std::size_t const acc = [ k, &dims ]<std::size_t... J>(std::index_sequence<J...>)
      {
        return kumi::fold_left([ k ](std::size_t s, auto d)
                               { return align_up(s, d.second) + k * d.first; },
                               kumi::tuple {kumi::get<J>(dims)...},
                               std::size_t {0});
      }(std::make_index_sequence<I> {});

      if constexpr(I < N) return align_up(acc, alignof(kumi::element_t<I, Leaves>));
      else
      {
        constexpr std::size_t maxa =
            kumi::fold_left([](std::size_t a, auto d) { return a > d.second ? a : d.second; },
                            dims,
                            std::size_t {1});
        return align_up(acc, maxa);
      }
    }

    //================================================================================================================
    // The NESTED byte readout : per-level recursion over the kind's nesting, paced by the shape's
    // block hierarchy (`L` : 0 innermost .. `block_count - 1` outermost).
    //================================================================================================================

    // Forward declaration : `nested_region` / `nested_block` are mutually recursive (the
    // explicit-arg calls name-look-up here).
    template<typename R, std::size_t L, concepts::shape Shp>
    constexpr std::size_t nested_region(std::size_t W) noexcept;

    // `Wl`-element footprint of `R`'s top-level elements at level `L` : a fold over the element
    // pack at level `L - 1`.
    template<typename R, std::size_t L, concepts::shape Shp>
    constexpr std::size_t nested_block(std::size_t Wl) noexcept
    {
      return [ Wl ]<std::size_t... G>(std::index_sequence<G...>)
      {
        return (nested_region<element_value_t<R, G>, L - 1, Shp>(Wl) + ...);
      }(std::make_index_sequence<kumi::size_v<R>> {});
    }

    // Region of `R` over `W` elements at level `L` : a `W / W_L`-block run of the level's aligned
    // footprint.
    template<typename R, std::size_t L, concepts::shape Shp>
    constexpr std::size_t nested_region(std::size_t W) noexcept
    {
      constexpr std::size_t Wl = block_extent<L, Shp>();
      if constexpr(L == 0 || !has_nested_element_v<R>)
        return (W / Wl) * aligned_prefix<R, leaf_count_v<R>>(Wl);
      else return (W / Wl) * nested_block<R, L, Shp>(Wl);
    }

    // `index`-dependent byte offset of the `J`-th flattened leaf : blocks pace at level `L`, the
    // in-block offset recurses via `local_leaf_of`.
    template<typename R, std::size_t J, std::size_t L, concepts::shape Shp>
    constexpr std::size_t nested_step(std::size_t index) noexcept
    {
      constexpr std::size_t Wl = block_extent<L, Shp>();
      if constexpr(L == 0 || !has_nested_element_v<R>)
      {
        using leaf_t = kumi::element_t<J, leaves_t<R>>;
        return (index / Wl) * aligned_prefix<R, leaf_count_v<R>>(Wl) +
               (index % Wl) * sizeof(leaf_t);
      }
      else
      {
        constexpr std::size_t g = top_element_of<R, J>();
        constexpr std::size_t j = local_leaf_of<R, J>();
        return (index / Wl) * nested_block<R, L, Shp>(Wl) +
               nested_step<element_value_t<R, g>, j, L - 1, Shp>(index % Wl);
      }
    }

    // Aligned byte origin of leaf `J` at level `L` : the preceding top-level regions plus the
    // in-element origin ; a compile-time constant.
    template<typename R, std::size_t J, std::size_t L, concepts::shape Shp>
    constexpr std::size_t nested_origin() noexcept
    {
      constexpr std::size_t Wl = block_extent<L, Shp>();
      if constexpr(L == 0 || !has_nested_element_v<R>) return aligned_prefix<R, J>(Wl);
      else
      {
        constexpr std::size_t g      = top_element_of<R, J>();
        constexpr std::size_t j      = local_leaf_of<R, J>();
        std::size_t           prefix = 0;
        [ &prefix ]<std::size_t... G>(std::index_sequence<G...>)
        {
          ((G < g ? (prefix += nested_region<element_value_t<R, G>, L - 1, Shp>(Wl))
                  : std::size_t {0}),
           ...);
        }(std::make_index_sequence<kumi::size_v<R>> {});
        return prefix + nested_origin<element_value_t<R, g>, j, L - 1, Shp>();
      }
    }

    // The record a list of axes paces : the field axis' element, the last-seen element otherwise —
    // a type-level walk, so range-safe without a field axis.
    template<typename Fallback, typename... A> struct record_of
    {
      using type = Fallback;
    };
    template<typename Fallback, typename A0, typename... As> struct record_of<Fallback, A0, As...>
    {
      using type = __::conditional_t<A0::is_field,
                                     typename A0::element_type,
                                     typename record_of<typename A0::element_type, As...>::type>;
    };

    //================================================================================================================
    // The AXES : ground truth of the arrangement — the ordered product of the space's axes (one
    // per shape extent plus the field axis, spliced by the order); templated on the axes alone.
    //================================================================================================================
    template<typename... Axes> struct axes_t : self_property<axes_t<Axes...>, axes_id>
    {
      using type                         = axes_t;

      // The axis list as the kumi product the protocol runs over.
      using axes_list                    = kumi::tuple<Axes...>;

      static constexpr std::size_t naxes = sizeof...(Axes);

      // Slot of the field axis (first axis with `is_field`), `naxes` when none — via `kumi::locate`
      // on `axes_list`.
      static constexpr std::size_t field_pos =
          kumi::locate(axes_list {},
                       [](auto const& a) { return std::remove_cvref_t<decltype(a)>::is_field; });

      // The record the axes pace : the field element, the spatial axes' element, or the empty
      // record (range-safe : `field_pos` may be `naxes`).
      using record = typename record_of<kumi::tuple<>, Axes...>::type;

      // The record's leaf count — the same value the field axis' own `count` reports.
      static constexpr std::size_t                        leaf_count = leaf_count_v<record>;

      //================================================================================================================
      // Whether the reading is BLOCKED (field penultimate) : `W` = the shape's last flat extent,
      // pitch the record's aligned `W`-element footprint.
      //================================================================================================================
      template<concepts::shape Shp> static constexpr bool blocked() noexcept
      {
        // Field penultimate over >= 2 spatial axes, non-zero static last extent (a zero one would
        // divide by `W = 0`).
        return naxes >= 3 && field_pos == naxes - 2 && last_extent<Shp>() > 0;
      }

      //================================================================================================================
      // Whether the reading is NESTED : a nested record kind over a shape with a nested block
      // hierarchy (`block_count >= 2`) — keyed on (kind nesting, block hierarchy) alone.
      //================================================================================================================
      template<concepts::shape Shp> static constexpr bool nested_blocked() noexcept
      {
        return is_static_nested_v<Shp> && block_count<Shp>() >= 2 && has_nested_element_v<record>;
      }

      //================================================================================================================
      // The block length `W` : the one fact the readout branches on — 1 (the record run), the last
      // flat extent (blocked), or `count` (flat).
      //================================================================================================================
      template<concepts::shape Shp>
      static constexpr std::size_t block_extent(std::size_t count) noexcept
      {
        if constexpr(field_pos == naxes - 1) return std::size_t {1}; // the record run
        else if constexpr(blocked<Shp>()) return last_extent<Shp>(); // the last flat axis
        else return count;                                           // the whole domain
      }

      //================================================================================================================
      // The byte readout : `index · unit` (record run / flat walk), or the blocked decompose
      // `(index / W)·P + (index % W)·elsize`.
      //================================================================================================================
      template<concepts::shape Shp>
      static constexpr std::size_t step(kwk::config::position_type index,
                                        std::size_t                elsize) noexcept
      {
        if constexpr(blocked<Shp>())
        {
          constexpr std::size_t W = last_extent<Shp>();
          return (index / W) * aligned_prefix<record, leaf_count>(W) + (index % W) * elsize;
        }
        else
        {
          std::size_t const unit =
              (field_pos == naxes - 1) ? aligned_prefix<record, leaf_count>(1) : elsize;
          return index * unit;
        }
      }

      //================================================================================================================
      // NESTED per-leaf offset : recurses through the record's own grouping, `L = block_count - 1`
      // down to the flat `L = 0` single-`W` walk.
      //================================================================================================================
      template<std::size_t I, concepts::shape Shp>
      static constexpr std::size_t leaf_step(std::size_t index) noexcept
      {
        if constexpr(nested_blocked<Shp>())
          // The top record paces the outermost block level (`block_count - 1`), descending to 0.
          return nested_step<record, I, block_count<Shp>() - 1, Shp>(index);
        else return step<Shp>(index, sizeof(kumi::element_t<I, leaves_t<record>>));
      }

      //================================================================================================================
      // Region size over `count` elements : `(count / W) ·` the aligned `W`-element footprint — one
      // walk against the block length `W`.
      //================================================================================================================
      template<concepts::shape Shp>
      static constexpr std::size_t region_bytes(kwk::config::position_type count) noexcept
      {
        // The empty boundary is taken outright : the flat reading would divide by `W = count = 0`.
        if(count == 0) return std::size_t {0};
        // Nested readout : the recursive group walk, the top record pacing the outermost level.
        if constexpr(nested_blocked<Shp>())
          return nested_region<record, block_count<Shp>() - 1, Shp>(count);
        std::size_t const W = block_extent<Shp>(count);
        return (count / W) * aligned_prefix<record, leaf_count>(W);
      }

      constexpr axes_t() = default;

      //================================================================================================================
      // The I-th axis as its (empty) value : the ADL element access the kumi algorithms use.
      //================================================================================================================
      template<std::size_t I> KWK_ABI friend constexpr auto get(axes_t const&) noexcept
      {
        return std::tuple_element_t<I, axes_t> {};
      }

      //================================================================================================================
      // Exposes the axes as their own property (self-describing option).
      //================================================================================================================
      template<typename Self>
      [[nodiscard]] KWK_ABI constexpr decltype(auto) axes(this Self&& self) noexcept
      {
        using self_t = std::
            conditional_t<std::is_const_v<std::remove_reference_t<Self>>, axes_t const, axes_t>;
        return std::forward_like<Self>(static_cast<self_t&>(self));
      }
    };

    //================================================================================================================
    // Inference : the axes of a space — the field axis spliced into the ordered spatial axes by the
    // order's rule.
    //================================================================================================================
    // The splice rule an order carries : a type parameter of the storage-order option ; non-options
    // fall back to the default (field first — SoA).
    template<typename O> struct order_rule_of
    {
      using rule = splice_first;
    };
    template<storage_order_descriptor D, typename R>
    struct order_rule_of<storage_order_option<D, R>>
    {
      using rule = R;
    };

    // The field axis' slot for `M` spatial axes, selected by the rule ; a 0-D / one-axis
    // penultimate coincides with the first (byte-identical).
    template<typename Order, std::size_t M> constexpr std::size_t field_pos_of() noexcept
    {
      using Rule = typename order_rule_of<std::remove_cvref_t<Order>>::rule;
      if constexpr(std::is_same_v<Rule, splice_first>) return std::size_t {0};
      else if constexpr(std::is_same_v<Rule, splice_penultimate>)
        return (M >= 1 ? M - 1 : std::size_t {0});
      else return M; // splice_last
    }

    // The storage order recovered from the axes : inverse of `field_pos_of` — the slot names the
    // arrangement, so a view re-derives its order with none stored.
    template<typename Axes>
    using arrangement_order =
        __::conditional_t<(Axes::field_pos == Axes::naxes - 1),
                          aos_order_t,
                          __::conditional_t<(Axes::field_pos == 0), soa_order_t, aosoa_order_t>>;

    // The axis type for slot `I` with the field at `F` : the field axis, else the spatial axis of
    // element `El`, re-indexed to 0..M-1 (`along<N>`'s NTTP index).
    template<typename El, std::size_t F, std::size_t I>
    using axis_at = __::conditional_t<(I == F),
                                      axis_<field_id, El>,
                                      axis_<static_cast<std::int32_t>((I < F) ? I : (I - 1)), El>>;

    // Lift (element, field slot, the slot pack) to the `axes_t` that carries them.
    template<typename El, std::size_t F, typename Seq> struct axes_of_seq;
    template<typename El, std::size_t F, std::size_t... I>
    struct axes_of_seq<El, F, std::index_sequence<I...>>
    {
      using type = axes_t<axis_at<El, F, I>...>;
    };

    // The axes of a space of element kind `E` over `Shape` under `Order` : one spatial axis per
    // extent, plus the field axis at the rule's slot (a 0-D scalar keeps it as its sole axis).
    template<typename E, concepts::shape Shp, typename Order>
    using axes_of = __::conditional_t<
        kumi::concepts::product_type<std::remove_cvref_t<E>>,
        typename axes_of_seq<std::remove_cvref_t<E>,
                             field_pos_of<std::remove_cvref_t<Order>, Shp::flat_ndim>(),
                             std::make_index_sequence<Shp::flat_ndim + 1>>::type,
        typename axes_of_seq<
            std::remove_cvref_t<E>,
            (Shp::flat_ndim == 0 ? std::size_t {0} : Shp::flat_ndim),
            std::make_index_sequence<Shp::flat_ndim == 0 ? 1 : Shp::flat_ndim>>::type>;

  } // namespace __
} // namespace kwk

//====================================================================================================================
// The kumi PRODUCT protocol over the axes : `tuple_size` / `tuple_element` read the axis list,
// `kumi::builder` rebuilds it, ADL `get<I>` returns the I-th axis (an empty value).
//====================================================================================================================
#if !defined(KWK_DOXYGEN_INVOKED)
template<typename... Axes>
struct std::tuple_size<kwk::__::axes_t<Axes...>>
    : std::integral_constant<std::size_t, sizeof...(Axes)>
{
};

template<std::size_t I, typename... Axes> struct std::tuple_element<I, kwk::__::axes_t<Axes...>>
{
  using type = std::tuple_element_t<I, std::tuple<Axes...>>;
};

template<typename... Axes> struct kumi::builder<kwk::__::axes_t<Axes...>>
{
  using type                        = kwk::__::axes_t<Axes...>;

  // The axes product rebuilt from its element types (the axis types) — transformations re-form the
  // product through this.
  template<typename... As> using to = kwk::__::axes_t<std::remove_cvref_t<As>...>;

  // The product holds no state : every construction is the same empty value.
  template<typename... Args> [[nodiscard]] KUMI_ABI static constexpr auto make(Args&&...)
  {
    return type {};
  }

  template<typename... Args> [[nodiscard]] KUMI_ABI static constexpr auto build(Args&&...)
  {
    return type {};
  }
};
#endif

namespace kwk
{
  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief The axes of a space : the product of its individual axes

    The spatial axes (one per shape extent) plus the field axis at the order's splice position.

    @tparam Axes the axis types making up the arrangement (the pre-made descriptors are
    `kwk::along`, `kwk::implicit`, `kwk::axis` and `kwk::field`).
  **/
  //====================================================================================================================
  template<typename... Axes> using axes = __::axes_t<Axes...>;
} // namespace kwk
