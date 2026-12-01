//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/concepts/collection.hpp>
#include <kiwaku/concepts/fully.hpp>
#include <kiwaku/detail/abi.hpp>
#include <kiwaku/detail/type_traits.hpp>
#include <kiwaku/settings/accessor.hpp>
#include <kiwaku/settings/allocator.hpp>
#include <kiwaku/settings/callable.hpp>
#include <kiwaku/settings/kind.hpp>
#include <kiwaku/settings/layout.hpp>
#include <kiwaku/settings/options.hpp>
#include <kiwaku/settings/source.hpp>
#include <kiwaku/settings/source/collection_source.hpp>
#include <kiwaku/utility/layout/axes.hpp>
#include <kiwaku/utility/layout/shape.hpp>
#include <kiwaku/utility/layout/stride.hpp>
#include <kiwaku/utility/topology.hpp>

#include <cstddef>
#include <type_traits>

namespace kwk
{
  namespace __
  {

    // GCC 16 type/value-mismatch : give a dependent nested name a `using` alias before it
    // enters a template argument list.
    template<typename O>
    concept is_offset_field = std::is_same_v<slot_id_of<O>, offset_id>;

    // An empty value carrier : a type travels a constexpr fold as a value, read back off its
    // `type`.
    template<typename T> struct type_value
    {
      using type = T;
    };

    // The bag's `source` value (void when the slot is absent) : the `maybe` binder's `.value`,
    // unnamed when absent.
    template<typename M> static constexpr auto slot_value_of()
    {
      if constexpr(requires(M const& m) { m.value; })
        return type_value<std::remove_cvref_t<decltype(std::declval<M const&>().value)>> {};
      else return type_value<void> {};
    }
    template<typename M>
    using source_slot_t = typename std::remove_cvref_t<decltype(slot_value_of<M>())>::type;

    // The single routing fact of the construction : whether the bag's `source` slot holds a
    // collection (a collection source) rather than a byte region.
    template<typename Bag>
    concept bag_holds_collection = is_collection_source_option<
        source_slot_t<decltype(get<kwk::source>(std::declval<Bag const&>()))>>;

    // The components a managed view / table reads off a held collection, at the type level. The
    // storage order is NOT one of them : it is recovered from the stored layout below.
    template<kwk::__::collection_like C> struct source_components
    {
      using kind_t   = std::remove_cvref_t<C>::value_type;
      using shape_t  = std::remove_cvref_t<decltype(std::declval<C const&>()->shape())>;
      using stride_t = std::remove_cvref_t<decltype(std::declval<C const&>()->stride())>;
      using axes_t   = std::remove_cvref_t<decltype(std::declval<C const&>()->axes())>;
      using topo_t   = std::remove_cvref_t<decltype(std::declval<C const&>()->topology())>;
      using acc_t    = std::remove_cvref_t<decltype(std::declval<C const&>()->accessor())>;
    };

    // Refused : the curve over a re-based sub-region is not the source's curve restricted to the
    // slice.
    template<typename Bag>
    concept parametric_rebase =
        bag_holds_collection<Bag> &&
        decltype(get<kwk::offset>(std::declval<Bag const&>()))::has_value &&
        source_components<std::remove_cv_t<typename source_slot_t<decltype(get<kwk::source>(
            std::declval<Bag const&>()))>::element_type>>::acc_t::parametric_sink;

    // A field view keeps the parent's multi-leaf axes : a leaf-only kind cannot re-derive that
    // geometry.
    template<kwk::__::collection_like C>
    inline constexpr bool keeps_parent_axes_v = []()
    {
      using kind_t = source_components<C>::kind_t;
      using axes_t = source_components<C>::axes_t;
      return axes_t::leaf_count != kwk::__::leaf_count_v<kind_t>;
    }();

    struct no_match_order
    {
    };

    template<typename Shp, typename Str, typename Ord>
    static constexpr bool canonical_stride_match() noexcept
    {
      if constexpr(std::is_same_v<Ord, no_match_order> || !concepts::fully_static<Shp> ||
                   !concepts::fully_static<Str>)
        return false;
      else return (kwk::to_stride(Shp {}, Ord {}) == Str {});
    }

    template<typename Shp, typename Str> struct canonical_stride_order
    {
      using row_order_t = std::remove_cv_t<decltype(kwk::row_major_order)>;
      using col_order_t = std::remove_cv_t<decltype(kwk::column_major_order)>;
      using type        = __::conditional_t<
          concepts::fully_static<Shp> && concepts::fully_static<Str>,
          __::conditional_t<canonical_stride_match<Shp, Str, row_order_t>(),
                            row_order_t,
                            __::conditional_t<canonical_stride_match<Shp, Str, col_order_t>(),
                                              col_order_t,
                                              no_match_order>>,
          row_order_t>;
    };

    template<kwk::__::collection_like C> struct source_order_of
    {
      using kind_t    = source_components<C>::kind_t;
      using shape_t   = source_components<C>::shape_t;
      using stride_t  = source_components<C>::stride_t;
      using axes_t    = source_components<C>::axes_t;
      using product_t = __::arrangement_order<axes_t>;

      using type      = __::conditional_t<kumi::concepts::product_type<kind_t>,
                                          product_t,
                                          typename canonical_stride_order<shape_t, stride_t>::type>;
    };
    template<kwk::__::collection_like C>
    using source_order_of_t = typename source_order_of<C>::type;

    // The presets share types (`soa_order` IS `row_major_order`) : the three arrangements name
    // every recovered order.
    template<typename Order> constexpr auto order_constant() noexcept
    {
      static_assert(!std::same_as<Order, no_match_order>,
                    "[KWK] - a view / table over a collection source requires the source laid "
                    "out in its canonical stride (re-lay it out, or slice it)");
      if constexpr(std::same_as<Order, kwk::__::soa_order_t>) return kwk::soa_order;
      else if constexpr(std::same_as<Order, kwk::__::aos_order_t>) return kwk::aos_order;
      else return kwk::aosoa_order;
    }

    struct region_fit_result
    {
      std::size_t required;
      std::size_t available;
      bool        fits;
    };
    template<typename Kind, typename Axes, typename ReqShp, typename BaseShp, bool Exact = true>
    static constexpr region_fit_result region_fit_of(kwk::config::position_type req_count,
                                                     kwk::config::position_type base_count) noexcept
    {
      std::size_t const required  = Axes::template region_bytes<ReqShp>(req_count);
      std::size_t const available = Axes::template region_bytes<BaseShp>(base_count);
      return {required,
              available,
              required <= available &&
                  (!kumi::concepts::product_type<Kind> || !Exact || required == available)};
    }

    template<kwk::__::collection_like C, typename Shp, bool Exact = true>
    static constexpr bool region_fit() noexcept
    {
      using kind_t   = source_components<C>::kind_t;
      using order_t  = source_order_of_t<C>;
      using shape_t  = source_components<C>::shape_t;
      using src_axes = kwk::__::axes_of<kind_t, shape_t, order_t>;

      if constexpr(!concepts::fully_static<Shp> || !concepts::fully_static<shape_t>) return true;
      else
        return region_fit_of<kind_t, src_axes, Shp, shape_t, Exact>(
                   static_cast<kwk::config::position_type>(Shp {}.size()),
                   static_cast<kwk::config::position_type>(shape_t {}.size()))
            .fits;
    }

    template<kwk::__::collection_like C> static constexpr bool source_canonical_of() noexcept
    {
      using shape_t  = source_components<C>::shape_t;
      using stride_t = source_components<C>::stride_t;
      using order_t  = source_order_of_t<C>;
      return !concepts::fully_static<shape_t> || !concepts::fully_static<stride_t> ||
             canonical_stride_match<shape_t, stride_t, order_t>();
    }
    // A non-collection `C` makes the helper's constraint fail : the concept is simply false.
    template<typename C>
    concept source_canonical = source_canonical_of<C>();

    // Slot value : a `kumi::field` wrapper carries its payload (`inner_type`) — read by
    // function, not `conditional_t`.
    template<typename O>
    concept wrapped_slot = requires { typename std::remove_cvref_t<O>::inner_type; };
    template<typename O> static constexpr auto slot_payload_of()
    {
      if constexpr(wrapped_slot<O>)
        return type_value<typename std::remove_cvref_t<O>::inner_type::type> {};
      else return type_value<std::remove_cvref_t<O>> {};
    }
    template<typename O>
    using slot_payload_t = typename std::remove_cvref_t<decltype(slot_payload_of<O>())>::type;

    // The allowlist : source / offset / shape / stride / kind / recovered order / the whole
    // pipeline — the unit of replacement, a single stage or addressing mode refused.
    template<kwk::__::collection_like C, typename O, bool Rebase>
    static constexpr bool field_ok_of() noexcept
    {
      using o_t          = std::remove_cvref_t<O>;
      using id_t         = o_t::identifier_type;
      using val_t        = slot_payload_t<O>;
      using base_kind_t  = source_components<C>::kind_t;
      using base_order_t = source_order_of_t<C>;
      using base_shape_t = source_components<C>::shape_t;
      using base_acc_t   = source_components<C>::acc_t;
      using flat_shape_t = decltype(kumi::flatten_all(std::declval<base_shape_t const&>()));

      constexpr bool parametric_base = base_acc_t::parametric_sink;
      constexpr bool flat_base       = kumi::size_v<base_shape_t> == kumi::size_v<flat_shape_t>;

      if constexpr(std::is_same_v<id_t, source_id> || std::is_same_v<id_t, accessor_id> ||
                   std::is_same_v<id_t, stride_id>)
        return true;
      else if constexpr(std::is_same_v<id_t, offset_id>) return !parametric_base;
      else if constexpr(std::is_same_v<id_t, shape_id>)
        return region_fit<C, val_t, !Rebase>() &&
               (std::is_same_v<val_t, base_shape_t> || (flat_base && !parametric_base));
      else if constexpr(std::is_same_v<id_t, kind_id>)
      {
        using el_t = val_t::element_type;
        return std::is_same_v<el_t, base_kind_t>;
      }
      else if constexpr(std::is_same_v<id_t, storage_order_id>)
        return std::is_same_v<val_t, base_order_t>;
      else return false;
    }
    template<typename C, typename O, bool Rebase = true>
    concept field_ok = field_ok_of<C, O, Rebase>();

    template<kwk::__::collection_like C> static constexpr bool fresh_source_of() noexcept
    {
      using kind_t       = source_components<C>::kind_t;
      using shape_t      = source_components<C>::shape_t;
      using axes_t       = source_components<C>::axes_t;
      using topo_t       = source_components<C>::topo_t;
      using order_t      = source_order_of_t<C>;
      using fresh_axes_t = kwk::__::axes_of<kind_t, shape_t, order_t>;
      using fresh_topo_t = kwk::as_topology_t<kind_t, order_t, shape_t>;

      return !C::has_finder && std::same_as<topo_t, fresh_topo_t> &&
             std::same_as<axes_t, fresh_axes_t> && source_canonical<C>;
    }
    template<typename C>
    concept fresh_source = fresh_source_of<C>();

    // Function-form, so `conditional_t` never forms the `element_type` of a non-collection-source
    // slot.
    template<typename O> static constexpr auto source_of_of()
    {
      if constexpr(is_collection_source_option<O>)
        return type_value<typename std::remove_cvref_t<O>::element_type> {};
      else return type_value<void> {};
    }
    template<typename O>
    using source_of_t = typename std::remove_cvref_t<decltype(source_of_of<O>())>::type;

    // The held collection (void when none) : left fold, the non-void operand winning (void is the
    // identity).
    template<typename... Opts> static constexpr auto held_source_of()
    {
      return kumi::fold_left(
          [ & ](auto const& a, auto const& b)
          {
            using at = std::remove_cvref_t<decltype(a)>::type;
            if constexpr(std::is_same_v<at, void>) return b;
            else return a;
          },
          kumi::tuple {type_value<source_of_t<Opts>> {}...},
          type_value<void> {});
    }
    template<typename... Opts>
    using held_source_t = typename std::remove_cvref_t<decltype(held_source_of<Opts...>())>::type;

    // Without a collection source the only restriction is `offset` : it needs a source collection
    // to anchor against.
    template<typename C, typename... Opts> static constexpr bool valid_options_of() noexcept
    {
      constexpr bool rebase = (is_offset_field<Opts> || ...);
      if constexpr(std::is_same_v<C, void>) return !rebase;
      else return fresh_source<C> && (field_ok<C, Opts, rebase> && ...);
    }
    template<typename... Opts>
    concept valid_options = valid_options_of<held_source_t<Opts...>, Opts...>();

    // The rebase offset a bag carries (0 when absent) : the `kwk::offset` payload is an
    // `offset_option`, read as a flat `position_type`.
    template<typename Bag> static constexpr auto rebase_offset_of(Bag const& bag)
    {
      return static_cast<kwk::config::position_type>(
          get<kwk::offset>(bag).value_or(kwk::__::offset_option {0}));
    }

    // The collection-derived bag : kind, recovered order, merged shape, whole accessor, the
    // re-pointed value source — the user's bag merged on top.
    template<kwk::__::collection_like Col, typename Bag>
    [[nodiscard]] constexpr auto collection_bag(Col& col, Bag const& bag)
    {
      using kind_t                     = source_components<Col>::kind_t;
      using order_t                    = source_order_of_t<Col>;
      using shape_t                    = source_components<Col>::shape_t;
      using axes_t                     = source_components<Col>::axes_t;
      using topology_t                 = source_components<Col>::topo_t;

      constexpr bool is_product        = kumi::concepts::product_type<kind_t>;
      constexpr bool function_backed   = Col::has_generator;
      constexpr bool keeps_parent_axes = keeps_parent_axes_v<Col>;
      constexpr bool owns_region       = owns_region_of<Bag>;
      constexpr bool rebase            = decltype(get<kwk::offset>(bag))::has_value;

      // The merged shape (the user's of_shape ?: the collection's) and the rebase offset (a
      // `kwk::__::offset_option` payload, read as a flat `position_type`).
      auto           shp               = get<kwk::of_shape>(bag).value_or(col->shape());
      auto           off               = rebase_offset_of(bag);

      // The re-pointed value source (a `source` field for a storage-backed collection, a
      // `callable` field for a function-backed one).
      auto const     value_source      = [ & ]
      {
        if constexpr(function_backed)
        {
          using gen_t = std::remove_cvref_t<decltype(col->generator())>;
          if constexpr(rebase)
            return kwk::callable = __::offset_callable<gen_t> {col->generator(), off};
          else return kwk::callable = col->generator();
        }
        else if constexpr(is_product)
        {
          return kwk::source = __::collection_source_option<Col> {&col};
        }
        else
        {
          // The re-point : per-leaf readout at the fiber's leaf index (a field view), the
          // single-`W` walk otherwise.
          auto const shift = [ & ]
          {
            if constexpr(!rebase) return kwk::config::position_type {0};
            else if constexpr(keeps_parent_axes)
              return axes_t::template leaf_step<topology_t::leaf_index, shape_t>(off);
            else return axes_t::template step<shape_t>(off, sizeof(kind_t));
          }();
          return kwk::source = col->storage().data() + shift;
        }
      }();

      // The finder, when the collection is associative (a slicer / associative route).
      auto const finder = [ & ]
      {
        if constexpr(Col::has_finder) return kumi::tuple {kwk::finder = col->finder()};
        else return kumi::tuple<> {};
      }();

      // Re-based product view : per-leaf origins shifted, axes re-derived over the merged
      // shape ; a table owns a fresh region and re-derives its own bundle.
      auto const rebase_extras = [ & ]
      {
        if constexpr(is_product && rebase && !owns_region)
        {
          using new_axes_t = kwk::__::axes_of<kind_t, std::remove_cvref_t<decltype(shp)>, order_t>;
          auto const new_bundle = [ & ]<std::size_t... I>(std::index_sequence<I...>)
          {
            return kwk::bundle<
                kind_t,
                kwk::fiber_t<kumi::element_t<I, kwk::__::leaves_t<kind_t>>, kwk::_>...> {
                (kumi::get<I>(col->topology()).offset() +
                 axes_t::template leaf_step<I, shape_t>(off))...};
          }(std::make_index_sequence<kwk::__::leaf_count_v<kind_t>> {});
          return kumi::tuple {__::topology = KWK_FWD(new_bundle), __::axes = new_axes_t {}};
        }
        else return kumi::tuple<> {};
      }();

      auto const scalar_extras = [ & ]
      {
        if constexpr(!is_product && keeps_parent_axes)
          return kumi::tuple {__::axes = axes_t {}, __::topology = KWK_FWD(col->topology())};
        else return kumi::tuple<> {};
      }();

      auto const base_fields = kumi::tuple {kwk::kind          = col->kind(),
                                            kwk::storage_order = order_constant<order_t>(),
                                            kwk::of_shape      = shp,
                                            kwk::__::pipeline  = col->accessor(),
                                            KWK_FWD(value_source)};
      return kumi::apply(
          [](auto&&... fs) { return kwk::options {KWK_FWD(fs)...}; },
          kumi::cat(base_fields, KWK_FWD(finder), KWK_FWD(rebase_extras), KWK_FWD(scalar_extras)));
    }

    template<typename Shp> struct span_of_stride_fn
    {
      Shp                                 shp;
      template<typename S> constexpr auto operator()(S const& st) const
      {
        return static_cast<kwk::config::position_type>(st.cosize(shp));
      }
    };

    template<kwk::__::collection_like Col, typename Bag>
    static constexpr void check_collection_source(Col const& col, Bag const& bag)
    {
      using order_t              = source_order_of_t<Col>;
      using shape_t              = source_components<Col>::shape_t;
      using stride_t             = source_components<Col>::stride_t;
      using kind_t               = source_components<Col>::kind_t;
      using axes_t               = source_components<Col>::axes_t;

      constexpr bool rebase      = decltype(get<kwk::offset>(bag))::has_value;
      constexpr bool owns_region = owns_region_of<Bag>;
      auto const     off         = rebase_offset_of(bag);

      // A dynamic (shape, stride) is checked at runtime : a static source was decided by the
      // type-level gate.
      if constexpr(!(concepts::fully_static<shape_t> && concepts::fully_static<stride_t>))
        if(col->stride() != kwk::to_stride(col->shape(), order_constant<order_t>()))
          KWK_ERROR("[KWK] - a view / table over a collection source requires the source laid out "
                    "in its canonical stride");

      auto const shp             = get<kwk::of_shape>(bag).value_or(col->shape());
      using shp_t                = std::remove_cvref_t<decltype(shp)>;
      constexpr bool static_geom = concepts::fully_static<shp_t> && concepts::fully_static<shape_t>;

      // The offset runs past the region : the guard precedes the (unsigned) subtraction.
      auto const     source_count = static_cast<kwk::config::position_type>(col->shape().size());
      if(off > source_count)
        KWK_ERROR("[KWK] - the offset runs past the source collection's region");
      auto const available_count = source_count - off;

      auto const span = get<kwk::of_stride>(bag)
                            .transform(span_of_stride_fn<shp_t> {shp})
                            .value_or(static_cast<kwk::config::position_type>(shp.size()));

      if constexpr(rebase)
      {
        if constexpr(!owns_region && axes_t::template blocked<shape_t>() &&
                     !axes_t::template nested_blocked<shape_t>())
        {
          constexpr std::size_t W = kwk::__::last_extent<shape_t>();
          // A blocked window keeps the source's block structure ; a flat window must stay
          // inside the block the anchor lands in.
          bool const            keeps_block =
              axes_t::template blocked<shp_t>()
                  ? off % W == 0 && kwk::__::last_extent<shp_t>() == W
                  : static_cast<std::size_t>(off % W) + static_cast<std::size_t>(span) <= W;
          if(!keeps_block)
            KWK_ERROR("[KWK] - a re-based view over a blocked (AoSoA / tiled) source must keep the "
                      "source's block structure : a block-aligned anchor, and a window that paces "
                      "the blocks whole or stays inside the anchored block");
        }
      }
      else if constexpr(!static_geom)
      {
        using src_axes = kwk::__::axes_of<kind_t, shape_t, order_t>;
        auto const fit = region_fit_of<kind_t, src_axes, shp_t, shape_t, true>(
            static_cast<kwk::config::position_type>(shp.size()), source_count);
        if(fit.required > fit.available)
          KWK_ERROR("[KWK] - the view's region does not fit the source collection's region");
        if constexpr(kumi::concepts::product_type<kind_t>)
          if(fit.required != fit.available)
            KWK_ERROR("[KWK] - a product view / table keeps the source collection's record count");
      }

      auto const required =
          owns_region ? static_cast<kwk::config::position_type>(shp.size()) : span;
      if(required > available_count)
        KWK_ERROR("[KWK] - the region does not fit the source collection's region");
    }

  }
} // namespace kwk
