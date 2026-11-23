//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/memory/blob.hpp>
#include <kiwaku/memory/algorithms/copy.hpp>
#include <kiwaku/utility/layout.hpp>
#include <kiwaku/utility/layout/axes.hpp>
#include <kiwaku/utility/accessor.hpp>
#include <kiwaku/utility/topology.hpp>
#include <kiwaku/detail/product_type.hpp>
#include <kiwaku/detail/type_traits.hpp>
#include <kiwaku/fwd.hpp>
#include <kiwaku/container/collection.hpp>
#include <kiwaku/settings/options.hpp>
#include <kiwaku/settings/kind.hpp>
#include <kiwaku/settings/source.hpp>
#include <kiwaku/settings/allocator.hpp>
#include <kiwaku/settings/layout.hpp>
#include <kiwaku/settings/accessor.hpp>
#include <kiwaku/settings/base_index.hpp>

namespace kwk
{
  template<typename... Ts>
  using as_alignment = std::integral_constant<std::size_t, kumi::_::max(alignof(Ts)...)>;

  template<typename T> inline constexpr std::size_t get_alignment = alignof(T);

  template<kumi::concepts::product_type T>
  inline constexpr std::size_t get_alignment<T> = kumi::apply_traits_t<as_alignment, T> {};

  namespace __
  {
    struct extract_source_fn
    {
      template<typename T> constexpr auto operator()(T&& t) const noexcept
      {
        using opt_t = std::remove_cvref_t<T>;
        if constexpr(is_initializer_list_source_v<opt_t>)
          return kwk::as<typename opt_t::value_type>();
        else if constexpr(requires { typename opt_t::element_type; })
          // The source option names its own element/record type (e.g. the SoA `tuple_option`,
          // whose `source_pointer` is a tuple of pointers rather than a pointer to a single record)
          // — inspect it directly instead of going through the pointee.
          return kwk::as<typename opt_t::element_type>();
        else
        {
          using qtype = decltype(source_pointer(KWK_FWD(t)));
          return kwk::as<std::remove_pointer_t<std::remove_cvref_t<qtype>>>();
        }
      }
    } inline constexpr extract_source_type;

    // Shape of a memory-backed source option, deduced through ADL (`shape_of` on the scalar /
    // range / array / tuple source options in their home namespace).
    struct shape_of_source_fn
    {
      template<typename E> constexpr auto operator()(E&& e) const noexcept
      {
        return shape_of(KWK_FWD(e));
      }
    } inline constexpr shape_of_source;

    // Product (SoA) as-written shape : drop the leading field axis to recover the record space over
    // which each field's fiber extends.
    constexpr auto drop_field_axis = [](auto const& as_written)
    { return kwk::as_shape(kumi::pop_front(as_written.self())); };

    // The function-backed value type is a member of the callable option itself
    // (`__::callable_option<C>::value_type`), deduced once at `kwk::callable = f`. There is no
    // separate value-type chain : the same option rides the bag verbatim and is packed into the
    // collection as its value sink (see `make_view_accessor`).

    // Byte size of the region of `count` elements of kind `E` under `Order` over `Shp` : the
    // single construction-time sizing fact of the (kind, shape, order) triple the construction
    // builds, so the region exactly fits the populated fibers. A product kind is the axes' own
    // fact — the aligned field blocks (flat SoA), the blocked run (nested SoA, or AoSoA) or the
    // record run (AoS); a uniform (scalar) kind is the plain `count * sizeof(E)` walk — computed
    // here, not through the axes, whose empty (0-D) form names no element to size.
    template<typename E, kwk::concepts::shape Shp, typename Order = kwk::__::soa_order_t>
    static constexpr std::size_t region_bytes_of(kwk::config::position_type count) noexcept
    {
      if constexpr(kumi::concepts::product_type<E>)
        return kwk::__::axes_of<E, Shp, Order>::template region_bytes<Shp>(count);
      else return static_cast<std::size_t>(count) * sizeof(E);
    }

    // The topology of a freshly-built region of `count` elements of kind `E` under `Order` over
    // `Shp` : the value-level twin of `as_topology_t` — a product kind yields the `make_bundle`
    // value (of the `as_bundle_t` type); a uniform (scalar) kind yields the single bare fiber
    // (origin 0, EBO). The region's byte size is the single `region_bytes_of` sizing fact. A
    // template (not a lambda) so the product-only branch is discarded, not instantiated, for the
    // other kind.
    template<typename E, typename Order, typename Shp>
    static constexpr auto built_topology(std::size_t& byte_size, kwk::config::position_type count)
    {
      byte_size = region_bytes_of<E, Shp, Order>(count);
      if constexpr(kumi::concepts::product_type<E>) return kwk::make_bundle<E, Order, Shp>(count);
      else return kwk::as_fiber_t<E> {};
    }

    // ── Managed views : a collection as the base of a view / table ──────────────────────────
    //
    // A `kwk::view` / `kwk::table` over a collection is built from a bag derived from the base's
    // own components : `options_of` re-expresses the base as a plain option bag (kind, the
    // storage order recovered from the base's stored layout, shape, the re-expressed addressing
    // stages), the builder merges that bag under the user's bag (`right_merge`, the user wins)
    // and builds the result with the single `build` derivation. The user may override only what
    // is compatible : a boundary (replaced, never composed) and a shape whose region fits the
    // base's — the rest of the traversal is frozen by the base.
    //
    // The base is NOT a source : it is a collection, carried by the bag's `base` slot as a
    // pointer-to-collection (`__::base_option`), and everything of it the builder reads goes
    // through the collection's public interface (`base()` on the option, the collection's own
    // member access behind it). A byte region — the pointer / array / range / IL sources — is
    // the bag's `source` slot, and the two routes are exclusive : a bag over a base may not
    // also carry a `source` (one field of the managed pack, rejected in `managed_option_ok`).
    //
    // The storage order is never a user-facing input for a managed view : the collection stores
    // no order (it is a construction-time fact, folded into the carried axes and bundle), so the
    // derived bag's order is RECOVERED from the base's stored layout (`base_order_of`) — a
    // product base carries its arrangement in its stored axes (the same recovery a sub-view
    // uses), a scalar base's order is read off its (shape, stride).
    //
    // A `static_assert` in the builder body is a hard error even in a SFINAE context (the
    // factory's deduced return type forces the body to instantiate inside a `requires`
    // expression), so the type-level compatibility of a managed base with the user's
    // option fields is a TRAIT : the `view_type` / `table_type` factories constrain their
    // signature with it, and an incompatible bag is simply not constructible. The runtime
    // residuals — a canonical-stride base, a dynamic-shape region fit, a canonical user
    // stride — stay in `check_collection_source` (KWK_ERROR).

    // NOTE : GCC 16 misclassifies a dependent nested name written DIRECTLY in a template
    // argument list as a value ("type/value mismatch ... expected a type"), so every such
    // name below is first introduced through a plain `using` alias and only the simple
    // alias ever enters a template argument.

    // The option that holds a collection base (as opposed to the byte-region source options).
    template<typename T> struct is_base_option : std::false_type
    {
    };
    template<kwk::__::collection_like C> struct is_base_option<__::base_option<C>> : std::true_type
    {
    };
    template<typename T>
    inline constexpr bool is_base_option_v = is_base_option<std::remove_cvref_t<T>>::value;

    // The value type a bag's `base` / `source` slot holds (void when the slot is absent) : read
    // off the slot's `maybe` binder without naming the absent slot's `.value` (a source-less bag
    // is a `maybe<void>` with no value member).
    template<typename M> struct source_slot_of
    {
      using type = void;
    };
    template<typename T> struct source_slot_of<maybe<T>>
    {
      using type = T;
    };
    template<typename M> using source_slot_t = typename source_slot_of<M>::type;

    // The single routing fact of the construction : whether the bag's `base` slot holds a
    // collection (a managed view's base) rather than a byte region.
    template<typename Bag> struct bag_holds_collection
    {
      using slot_t = source_slot_t<decltype(get<kwk::base>(std::declval<Bag const&>()))>;
      static constexpr bool value = is_base_option_v<slot_t>;
    };
    template<typename Bag>
    inline constexpr bool bag_holds_collection_v = bag_holds_collection<Bag>::value;

    // The base components a managed view reads off a held collection, at the type level. The
    // storage order is NOT one of them : it is recovered from the stored layout below.
    template<kwk::__::collection_like C> struct base_components
    {
      using kind_t   = std::remove_cvref_t<C>::value_type;
      using shape_t  = std::remove_cvref_t<decltype(std::declval<C const&>()->shape())>;
      using stride_t = std::remove_cvref_t<decltype(std::declval<C const&>()->stride())>;
      using axes_t   = std::remove_cvref_t<decltype(std::declval<C const&>()->axes())>;
      using topo_t   = std::remove_cvref_t<decltype(std::declval<C const&>()->topology())>;
      using acc_t    = std::remove_cvref_t<decltype(std::declval<C const&>()->accessor())>;
    };
    template<kwk::__::collection_like C>
    using base_shape_of_t = typename base_components<C>::shape_t;

    // The storage order the base is laid out in, recovered from its stored layout :
    //  - a product base carries its arrangement in its stored axes — the field axis' slot
    //    names it exactly (`arrangement_order`, the same recovery a sub-view uses) ;
    //  - a scalar base's order is read off its (shape, stride) : the canonical order whose
    //    stride matches — row-major when both match (a 1-D base, where the order is
    //    unobservable) or the shape is dynamic (the match defers to the runtime check in
    //    `check_collection_source`). A static base whose stride matches no canonical order
    //    yields `no_match_order` : the base is non-canonical and the factory constraint
    //    rejects it (SFINAE-soft).
    struct no_match_order
    {
    };

    // The stride-match comparison : the canonical stride of `Shp` under `Ord` equals `Str`.
    // Formed only when the order is a real order and the (shape, stride) pair is fully static :
    // the default (no match) is the answer otherwise, no expression formed. The single
    // comparison primitive behind both `canonical_stride_order` and `base_canonical`.
    template<typename Shp, typename Str, typename Ord, typename = void>
    struct canonical_stride_match
    {
      static constexpr bool value = false;
    };
    template<typename Shp, typename Str, typename Ord>
    struct canonical_stride_match<
        Shp,
        Str,
        Ord,
        std::enable_if_t<!std::is_same_v<Ord, no_match_order> && concepts::fully_static<Shp> &&
                         concepts::fully_static<Str>>>
    {
      static constexpr bool value = (kwk::to_stride(Shp {}, Ord {}) == Str {});
    };

    // The canonical-order match of a (shape, stride) pair : row-major first (the default — it
    // also answers a 1-D shape, where row and column match, and a dynamic pair, where the
    // runtime check in `check_collection_source` decides), column-major second, `no_match_order`
    // when neither matches. Composed over `canonical_stride_match` : one comparison primitive,
    // no stride type formed twice.
    template<typename Shp, typename Str, typename = void> struct canonical_stride_order
    {
      using type = std::remove_cv_t<decltype(kwk::row_major_order)>;
    };
    template<typename Shp, typename Str>
    struct canonical_stride_order<
        Shp,
        Str,
        std::enable_if_t<concepts::fully_static<Shp> && concepts::fully_static<Str>>>
    {
      using row_order_t = std::remove_cv_t<decltype(kwk::row_major_order)>;
      using col_order_t = std::remove_cv_t<decltype(kwk::column_major_order)>;
      using type =
          __::conditional_t<canonical_stride_match<Shp, Str, row_order_t>::value,
                            row_order_t,
                            __::conditional_t<canonical_stride_match<Shp, Str, col_order_t>::value,
                                              col_order_t,
                                              no_match_order>>;
    };

    template<kwk::__::collection_like C> struct base_order_of
    {
      using kind_t    = base_components<C>::kind_t;
      using shape_t   = base_components<C>::shape_t;
      using stride_t  = base_components<C>::stride_t;
      using axes_t    = base_components<C>::axes_t;
      using product_t = arrangement_order<axes_t>;

      using type      = __::conditional_t<kumi::concepts::product_type<kind_t>,
                                          product_t,
                                          typename canonical_stride_order<shape_t, stride_t>::type>;
    };
    template<kwk::__::collection_like C> using base_order_of_t = typename base_order_of<C>::type;

    // The storage-order constant of a recovered order type : the presets share their types
    // (`soa_order` is `row_major_order`, `aos_order` is `column_major_order`), so the three
    // arrangement types name every recovered order. A `no_match_order` here means the base
    // slipped past the factory constraint (a direct `kwk::builder` call) — a hard error with
    // the message the runtime check would throw.
    template<typename Order> constexpr auto order_constant() noexcept
    {
      static_assert(!std::same_as<Order, no_match_order>,
                    "[KWK] - a managed view / table requires a base laid out in its canonical "
                    "stride (re-lay it out, or use make_view)");
      if constexpr(std::same_as<Order, kwk::__::soa_order_t>) return kwk::soa_order;
      else if constexpr(std::same_as<Order, kwk::__::aos_order_t>) return kwk::aos_order;
      else return kwk::aosoa_order;
    }

    // The stage tuple type of a pipeline : the type of its public `stages` tuple.
    template<typename P> struct stage_tuple_of
    {
      using type = kumi::tuple<>;
    };
    // `kwk::pipeline` is qualified : the unqualified name resolves to the `__::pipeline`
    // accessor-id constant inside this namespace, not the class template.
    template<typename... S> struct stage_tuple_of<kwk::pipeline<S...>>
    {
      using type = kumi::tuple<S...>;
    };
    template<typename P>
    using stage_tuple_t = typename stage_tuple_of<std::remove_cvref_t<P>>::type;

    // One stage of the base's pipeline, at the type level : re-expressible iff it is a setting
    // of the option bag — a boundary (the option IS the stage), the origin shift (the
    // `base_index` it is), the continuous quantizer, a parametric sink (its `traversal`). The
    // affine sink is the default addressing : re-expressible, but it contributes no stage
    // (the empty tuple). Any other stage (a custom adapter) makes the pipeline
    // non-re-expressible.
    template<typename Stage, typename = void> struct stage_reexpression
    {
      static constexpr bool reexpressible = false;
      using type                          = kumi::tuple<>;
    };
    template<typename T> struct stage_reexpression<boundary_option<T>, void>
    {
      static constexpr bool reexpressible = true;
      using type                          = kumi::tuple<boundary_option<T>>;
    };
    template<std::size_t N> struct stage_reexpression<shifted_base_t<N>, void>
    {
      static constexpr bool reexpressible = true;
      using type                          = kumi::tuple<shifted_base_t<N>>;
    };
    template<typename T> struct stage_reexpression<T, std::enable_if_t<is_continuous_v<T>>>
    {
      static constexpr bool reexpressible = true;
      using type                          = kumi::tuple<T>;
    };
    template<typename T> struct stage_reexpression<T, std::enable_if_t<is_parametric_v<T>>>
    {
      static constexpr bool reexpressible = true;
      using type                          = kumi::tuple<T>;
    };
    template<typename T>
    struct stage_reexpression<T, std::enable_if_t<is_traversal_v<T> && !is_parametric_v<T>>>
    {
      static constexpr bool reexpressible = true;
      using type                          = kumi::tuple<>;
    };

    // The re-expressed stage tuple of a pipeline (the re-expressible stages, in order) and
    // whether the whole pipeline is re-expressible.
    template<typename Stages> struct reexpressible_stages_of
    {
      static constexpr bool ok = true;
      using type               = kumi::tuple<>;
    };
    template<typename H, typename... R> struct reexpressible_stages_of<kumi::tuple<H, R...>>
    {
      using rest               = reexpressible_stages_of<kumi::tuple<R...>>;
      static constexpr bool ok = stage_reexpression<H>::reexpressible && rest::ok;
      using type = kumi::result::cat_t<typename stage_reexpression<H>::type, typename rest::type>;
    };

    // The region fit of a required region (laid out by `ReqAxes` over `ReqShp`, `req_count`
    // elements) against a base region (laid out by `BaseAxes` over `BaseShp`, `base_count`
    // elements) : the required region's bytes against the base's, and the fit — never more bytes
    // than the base, and for a product kind an EXACT byte match (the base's record count is kept,
    // the byte copy paces the leaf blocks on it). The one shared computation of the type-level
    // `region_fit` gate (which reads `fits`) and the runtime backstop in
    // `check_collection_source` (which reads `required` / `available` to keep its two distinct
    // messages).
    struct region_fit_result
    {
      std::size_t required;
      std::size_t available;
      bool        fits;
    };
    template<typename Kind, typename ReqAxes, typename ReqShp, typename BaseAxes, typename BaseShp>
    static constexpr region_fit_result region_fit_of(kwk::config::position_type req_count,
                                                     kwk::config::position_type base_count) noexcept
    {
      std::size_t const required  = ReqAxes::template region_bytes<ReqShp>(req_count);
      std::size_t const available = BaseAxes::template region_bytes<BaseShp>(base_count);
      return {required,
              available,
              required <= available &&
                  (!kumi::concepts::product_type<Kind> || required == available)};
    }

    // The region fit of the merged shape over the base's region, anchored at the origin. The
    // primary defers to the runtime check (a dynamic shape); the static specialization is the
    // type-level decision.
    template<kwk::__::collection_like C, typename Shp> struct region_fit
    {
      static constexpr bool value = true;
    };
    template<kwk::__::collection_like C, typename Shp>
      requires(kwk::concepts::fully_static<Shp> && kwk::concepts::fully_static<base_shape_of_t<C>>)
    struct region_fit<C, Shp>
    {
      using kind_t                = base_components<C>::kind_t;
      using order_t               = base_order_of_t<C>;
      using shape_t               = base_components<C>::shape_t;
      using axes_t                = base_components<C>::axes_t;
      using req_axes              = kwk::__::axes_of<kind_t, Shp, order_t>;

      static constexpr bool value = region_fit_of<kind_t, req_axes, Shp, axes_t, shape_t>(
                                        static_cast<kwk::config::position_type>(Shp {}.size()),
                                        static_cast<kwk::config::position_type>(shape_t {}.size()))
                                        .fits;
    };

    // A base is canonical when its stored stride is the canonical one for its recovered order.
    // A static base is decided here (type-level) ; an undecidable base (a dynamic shape or
    // stride) defers to the runtime check in `check_collection_source`.
    template<kwk::__::collection_like C> struct base_canonical
    {
      using shape_t               = base_components<C>::shape_t;
      using stride_t              = base_components<C>::stride_t;
      using order_t               = base_order_of_t<C>;

      static constexpr bool value = !concepts::fully_static<shape_t> ||
                                    !concepts::fully_static<stride_t> ||
                                    canonical_stride_match<shape_t, stride_t, order_t>::value;
    };

    // The value a slot carries : a bare option is its own value, but a slot stored wrapped in
    // a `kumi::field` (the finder / base_index / traversal / continuous settings) carries the
    // field's payload.
    template<typename O> struct slot_payload
    {
      using type = std::remove_cvref_t<O>;
    };
    template<typename Id, typename T> struct slot_payload<kumi::field<Id, T>>
    {
      using type = T;
    };
    template<typename O> using slot_payload_t = typename slot_payload<O>::type;

    // The identifier an option slot names (its `::identifier_type`) — the base_index match
    // below keys off it without a dependent nested name in a template argument.
    template<typename T> struct is_base_index_slot
    {
      using id_t                  = std::remove_cvref_t<T>::identifier_type;
      static constexpr bool value = std::is_same_v<id_t, base_index_id>;
    };
    template<typename T> inline constexpr bool is_base_index_slot_v = is_base_index_slot<T>::value;

    // A base_index slot must carry the base's own origin. The slot argument is a
    // `kumi::field` wrapper (the base_index setting is stored wrapped) : the identifier
    // rides the wrapper, the origin (`::value`) its payload.
    template<typename T, std::size_t Base> struct base_index_match
    {
      using val_t                 = slot_payload_t<T>;
      static constexpr bool value = val_t::value == Base;
    };
    template<typename T, std::size_t Base, typename = void> struct base_index_matches
    {
      static constexpr bool value = true;
    };
    template<typename T, std::size_t Base>
    struct base_index_matches<T, Base, std::enable_if_t<is_base_index_slot_v<T>>>
    {
      static constexpr bool value = base_index_match<T, Base>::value;
    };

    // One user option field against the base : the frozen traversal (a kind / storage order /
    // base index / addressing mode must equal the base's, a new one is rejected), and the
    // region fit of the shape the field would merge (only an `of_shape` field changes it). A
    // re-shape is only legal over a flat, non-parametric base (one contiguous, canonically
    // strided region — the curve over a re-shaped parametric base is not the base's curve
    // restricted to the slice). A `source` field is rejected too : a collection base IS the
    // value source of a managed view — a byte region alongside it would make the two routes
    // ambiguous.
    template<kwk::__::collection_like C, typename O> struct managed_option_ok
    {
      using o_t          = std::remove_cvref_t<O>;
      using id_t         = o_t::identifier_type;
      using val_t        = slot_payload_t<O>;
      using el_t         = val_t::element_type;
      using base_kind_t  = base_components<C>::kind_t;
      using base_order_t = base_order_of_t<C>;
      using base_shape_t = base_components<C>::shape_t;
      using base_acc_t   = base_components<C>::acc_t;
      using shp_t        = __::conditional_t<std::is_same_v<id_t, shape_id>, val_t, base_shape_t>;
      using flat_shape_t = decltype(kumi::flatten_all(std::declval<base_shape_t const&>()));

      static constexpr bool        parametric_base = base_acc_t::parametric_sink;
      static constexpr std::size_t base_c = base_origin_of<stage_tuple_t<base_acc_t>>::value;
      static constexpr bool flat_base = kumi::size_v<base_shape_t> == kumi::size_v<flat_shape_t>;

      static constexpr bool value =
          !std::is_same_v<id_t, source_id> &&
          (!std::is_same_v<id_t, kind_id> || std::is_same_v<el_t, base_kind_t>) &&
          (!std::is_same_v<id_t, storage_order_id> || std::is_same_v<val_t, base_order_t>) &&
          base_index_matches<o_t, base_c>::value && !std::is_same_v<id_t, finder_id> &&
          !std::is_same_v<id_t, callable_id> && !std::is_same_v<id_t, traversal_id> &&
          region_fit<C, shp_t>::value &&
          (std::is_same_v<shp_t, base_shape_t> || (flat_base && !parametric_base));
    };

    // A pack of option fields over one collection base : the base itself must be an
    // indexable, memory-backed collection (no finder — a generator base owns no addressable
    // storage and cannot be a source at all) with a FRESH topology and axes (a sliced /
    // field-view base carries its region offset in the bundle or its kept parent axes — a
    // managed view re-derives them from the region start, so those bases stay on make_view /
    // get<I>), a re-expressible pipeline and a canonical layout.
    template<kwk::__::collection_like C, typename... Opts> struct managed_collection_ok
    {
      using base_kind_t  = base_components<C>::kind_t;
      using base_shape_t = base_components<C>::shape_t;
      using base_axes_t  = base_components<C>::axes_t;
      using base_topo_t  = base_components<C>::topo_t;
      using base_acc_t   = base_components<C>::acc_t;
      using base_order_t = base_order_of_t<C>;
      using fresh_axes_t = kwk::__::axes_of<base_kind_t, base_shape_t, base_order_t>;
      using fresh_topo_t = kwk::as_topology_t<base_kind_t, base_order_t, base_shape_t>;

      static constexpr bool fresh_topology = std::is_same_v<base_topo_t, fresh_topo_t>;
      static constexpr bool fresh_axes     = std::is_same_v<base_axes_t, fresh_axes_t>;
      static constexpr bool reexpressible  = reexpressible_stages_of<stage_tuple_t<base_acc_t>>::ok;
      static constexpr bool no_finder      = !requires { std::declval<C const&>()->finder(); };

      static constexpr bool value = fresh_topology && fresh_axes && base_canonical<C>::value &&
                                    reexpressible && no_finder &&
                                    (managed_option_ok<C, Opts>::value && ...);
    };

    // A pack of option fields (a factory's argument list) : compatible unless it carries a
    // collection base (a bag holds at most one) that is incompatible with the other fields.
    template<typename O> struct pack_base
    {
      using type = kumi::tuple<>;
    };
    template<kwk::__::collection_like C> struct pack_base<__::base_option<C>>
    {
      using type = kumi::tuple<C>;
    };
    template<typename O> using base_pack_t = typename pack_base<std::remove_cvref_t<O>>::type;

    // The single source held, when there is one (void otherwise) — `element_t` is only
    // well-formed for a non-empty pack, so the lookup is gated before it is formed. (The
    // gate's condition lives in a helper member : GCC 16 mis-parses a dependent comparison
    // written directly in the enable_if's template argument.)
    template<typename P, std::size_t I> struct element_slot
    {
      static constexpr bool value = kumi::size_v<P> > I;
    };
    template<typename P, std::size_t I, typename = void> struct element_at
    {
      using type = void;
    };
    template<typename P, std::size_t I>
    struct element_at<P, I, std::enable_if_t<element_slot<P, I>::value>>
    {
      using type = kumi::element_t<I, P>;
    };

    // The check runs only when the pack holds a collection base : a `void` base names no
    // base at all, and `managed_collection_ok` is constrained to collection types, so the
    // non-collection case stays on the unconstrained primary and never names it.
    template<typename C, typename... Opts> struct managed_check
    {
      static constexpr bool value = true;
    };
    template<kwk::__::collection_like C, typename... Opts> struct managed_check<C, Opts...>
    {
      static constexpr bool value = managed_collection_ok<C, Opts...>::value;
    };

    template<typename... Opts> struct managed_bag_ok
    {
      using bases                 = kumi::result::cat_t<base_pack_t<Opts>...>;
      using base_t                = typename element_at<bases, 0>::type;
      static constexpr bool value = managed_check<base_t, Opts...>::value;
    };
    template<typename... Opts>
    inline constexpr bool                   managed_bag_ok_v = managed_bag_ok<Opts...>::value;

    // One bag field for one re-expressed stage of the base's pipeline : a boundary rides the
    // stage value verbatim (the option IS the stage), the origin shift re-expresses as the
    // `base_index` it is, the continuous quantizer and the parametric sink ride their settings
    // verbatim. (The affine sink never reaches here : it is filtered out of the re-expressed
    // tuple.)
    template<typename Stage> constexpr auto stage_field_of(Stage const& stage)
    {
      using stage_t = std::remove_cvref_t<Stage>;
      if constexpr(is_boundary_v<stage_t>) return (kwk::boundary = stage);
      else if constexpr(is_adapter_v<stage_t>)
        return (kwk::base_index = kumi::index<stage_shift<stage_t>::value>);
      else if constexpr(is_continuous_v<stage_t>) return (kwk::continuous = stage);
      else return (kwk::traversal = stage);
    }

    // The re-expressed stage values of a pipeline : the re-expressible stages in order (the
    // affine sink drops out — it is the default addressing, no setting of its own).
    template<typename S> constexpr auto keep_stage(S const& s)
    {
      if constexpr(kumi::size_v<typename stage_reexpression<std::remove_cvref_t<S>>::type> == 0)
        return kumi::tuple<> {};
      else return kumi::tuple {s};
    }
    template<typename... S> constexpr auto reexpressed_stages(kumi::tuple<S...> const& stages)
    {
      return kumi::apply([](auto const&... s) { return kumi::cat(keep_stage(s)...); }, stages);
    }

    // The option bag a managed view derives from a collection : the base's kind, the storage
    // order recovered from the base's stored layout, the base's shape and the re-expressed
    // addressing stages. No source / base (the base rides the user's bag, merged back in
    // `right_merge`), no topology / axes (they are re-derived from the merged (kind, order,
    // shape) — the fresh-topology gate and `check_collection_source` make the re-derivation
    // byte-identical), no pipeline (the stages re-fold through `make_view_accessor`).
    template<kwk::__::collection_like Col> [[nodiscard]] constexpr auto options_of(Col const& col)
    {
      auto const kept = reexpressed_stages(col->accessor().stages);
      return kumi::apply(
          [ & ](auto const&... st)
          {
            return kwk::options {kwk::kind          = col->kind(),
                                 kwk::storage_order = order_constant<base_order_of_t<Col>>(),
                                 kwk::of_shape      = col->shape(),
                                 stage_field_of(st)...};
          },
          kept);
    }

    // The RUNTIME compatibility gates for a managed view / table over a collection base. The
    // type-level facts (the frozen traversal, a fresh topology / axes, a re-expressible
    // pipeline, the static-geometry region fit, the static canonicality) are a SFINAE-soft
    // constraint on the factories (`__::managed_bag_ok_v`) — a `static_assert` here would
    // be a hard error even in a SFINAE context. Only the facts a value decides remain :
    //  - the base is laid out in its canonical stride, where its (shape, stride) is dynamic;
    //  - the region fit, where the merged shape carries a dynamic extent (and the product
    //    record count);
    //  - an explicit user stride is the canonical one for the merged shape.
    template<kwk::__::collection_like Col, typename Bag>
    static constexpr void check_collection_source(Col const& col, Bag const& bag)
    {
      using order_t  = base_order_of_t<Col>;
      using shape_t  = std::remove_cvref_t<decltype(col->shape())>;
      using stride_t = std::remove_cvref_t<decltype(col->stride())>;
      using kind_t   = std::remove_cvref_t<Col>::value_type;

      // A base whose (shape, stride) is not fully static is checked at runtime : the canonical
      // stride for its recovered order (a static base was already decided by the type-level
      // gate in `managed_collection_ok`).
      if constexpr(!(concepts::fully_static<shape_t> && concepts::fully_static<stride_t>))
        if(col->stride() != kwk::to_stride(col->shape(), order_constant<order_t>()))
          KWK_ERROR("[KWK] - a managed view / table requires a base laid out in its canonical "
                    "stride");

      auto const shp             = get<kwk::of_shape>(bag).value_or(col->shape());
      using shp_t                = std::remove_cvref_t<decltype(shp)>;
      constexpr bool static_geom = concepts::fully_static<shp_t> && concepts::fully_static<shape_t>;
      if constexpr(!static_geom)
      {
        // The runtime twin of the type-level `region_fit` : the same shared computation
        // (`region_fit_of`), the two distinct messages kept here.
        using req_axes  = kwk::__::axes_of<kind_t, shp_t, order_t>;
        using base_axes = std::remove_cvref_t<decltype(col->axes())>;
        auto const fit  = region_fit_of<kind_t, req_axes, shp_t, base_axes, shape_t>(
            static_cast<kwk::config::position_type>(shp.size()),
            static_cast<kwk::config::position_type>(col->shape().size()));
        if(fit.required > fit.available)
          KWK_ERROR("[KWK] - the view's region does not fit the base collection's region");
        if constexpr(kumi::concepts::product_type<kind_t>)
          if(fit.required != fit.available)
            KWK_ERROR("[KWK] - a product view / table keeps the base collection's record count");
      }

      // An explicit user stride must be the canonical one for the merged shape.
      if constexpr(decltype(get<kwk::of_stride>(bag))::has_value)
        if(get<kwk::of_stride>(bag).value != kwk::to_stride(shp, order_constant<order_t>()))
          KWK_ERROR("[KWK] - a managed view / table stride must be the canonical one for its "
                    "shape");
    }

    // The runtime gate for a borrowed view over a per-field pointer source (a product / SoA
    // source) : the view borrows ONE region anchored at the first field's pointer, and the read
    // path addresses every leaf as base + offset<I>() (the bundle's canonical per-leaf origins),
    // so each field's pointer must be exactly that address — separated allocations are not one
    // region and are refused. Owning tables are exempt : their fill copies each fiber from its
    // own pointer into the fresh region, so the pointers may live anywhere.
    template<typename Bundle, kumi::concepts::product_type Pointers>
    static constexpr void check_pointer_source(Bundle const& bundle, Pointers const& pointers)
    {
      auto const p0     = reinterpret_cast<std::byte const*>(kumi::get<0>(pointers));
      bool const misfit = [ & ]<std::size_t... I>(std::index_sequence<I...>)
      {
        return ((reinterpret_cast<std::byte const*>(kumi::get<I>(pointers)) !=
                 p0 + static_cast<std::ptrdiff_t>(bundle.template offset<I>())) ||
                ...);
      }(std::make_index_sequence<kumi::size_v<Pointers>> {});
      if(misfit)
        KWK_ERROR("[KWK] - a borrowed view over a per-field pointer source requires one canonical "
                  "region : every field's pointer must sit at the first field's address plus its "
                  "bundle offset (separated allocations need an owning table)");
    }

    // Select the concrete storage backend from what the option bag carries: an allocator /
    // `deduce_allocator` -> a fresh owning region; a memory-backed `source` -> shallow_blob
    // (borrowed); neither -> a fresh owning heap region. A function-backed space never reaches
    // here : the assembly packs the bag's `callable` option as the value sink and owns no storage
    // at all.
    template<typename E,
             kwk::concepts::shape  Shp,
             kwk::concepts::stride Stride,
             typename Order,
             typename Bag>
    static constexpr auto make_storage(Bag const& bag, std::size_t byte_size)
    {
      auto           src         = get<kwk::source>(bag);
      auto           base        = get<kwk::base>(bag);

      constexpr bool owns_region = decltype(get<kwk::__::deduce_allocator>(bag))::has_value ||
                                   decltype(get<kwk::allocator>(bag))::has_value;

      if constexpr(owns_region)
      {
        if constexpr(decltype(get<kwk::allocator>(bag))::has_value)
        {
          using A = typename decltype(get<kwk::allocator>(bag))::element_type;
          return kwk::blob<A> {A {}, byte_size};
        }
        else if constexpr(kwk::concepts::fully_static<Stride> && kwk::concepts::fully_static<Shp>)
        {
          using A =
              kwk::stack_allocator<region_bytes_of<E, Shp, Order>(
                                       static_cast<kwk::config::position_type>(Shp {}.size())),
                                   get_alignment<E>>;
          return kwk::blob<A> {};
        }
        else
        {
          return kwk::blob<kwk::heap_allocator> {kwk::heap_allocator {}, byte_size};
        }
      }
      else if constexpr(decltype(base)::has_value)
      {
        // A managed view over a collection : the storage is the borrowed base region — the
        // base's own storage bytes, mutability the held collection's constness (a const base
        // borrows read-only).
        auto*          p = source_pointer(base.value);
        constexpr bool borrowed =
            std::is_const_v<std::remove_pointer_t<decltype(source_pointer(base.value))>>;
        if constexpr(borrowed)
          return kwk::blob<kwk::shallow_blob<false>> {reinterpret_cast<std::byte const*>(p)};
        else return kwk::blob<kwk::shallow_blob<true>> {reinterpret_cast<std::byte*>(p)};
      }
      else if constexpr(decltype(src)::has_value)
      {
        auto pointers = source_pointer(src.value);
        if constexpr(kumi::concepts::product_type<std::remove_cvref_t<decltype(pointers)>>)
        {
          // A per-field pointer source (a product / SoA source) : the single borrowed region is
          // anchored at the FIRST field's pointer — the remaining fields are addressed from it
          // through the bundle's per-leaf byte offsets (their canonicality is checked in `build`
          // before this point : a borrowed view has one region, so the fields must be its
          // canonical layout).
          auto* const    p0       = kumi::get<0>(pointers);
          constexpr bool borrowed = std::is_const_v<std::remove_pointer_t<decltype(p0)>>;
          if constexpr(borrowed)
            return kwk::blob<kwk::shallow_blob<false>> {reinterpret_cast<std::byte const*>(p0)};
          else return kwk::blob<kwk::shallow_blob<true>> {reinterpret_cast<std::byte*>(p0)};
        }
        else
        {
          auto* const    p        = pointers;
          constexpr bool borrowed = std::is_const_v<std::remove_pointer_t<decltype(p)>>;
          if constexpr(borrowed)
            return kwk::blob<kwk::shallow_blob<false>> {reinterpret_cast<std::byte const*>(p)};
          else return kwk::blob<kwk::shallow_blob<true>> {reinterpret_cast<std::byte*>(p)};
        }
      }
      else
      {
        return kwk::blob<kwk::heap_allocator> {kwk::heap_allocator {}, byte_size};
      }
    }

    // The view : the storage-free, value-blind remapping of a position. The assembled chain is a
    // `kwk::pipeline` built by concatenating the bag's addressing stages : the `kwk::continuous`
    // front gate (the quantizer, when the bag carries it), the leading origin shift
    // `kwk::shifted_base<N>` folded from the `base_index` origin (elided for N == 0), the boundary
    // rule carried verbatim (the option built once by `kwk::boundary = kwk::clamp`, a single
    // construction authority), and the traversal sink — the explicit `kwk::traversal` setting (a
    // parametric `kwk::morton` / `kwk::hilbert`, or `kwk::affine`), defaulting to the affine dot
    // product. The order reproduces the former view exactly : base shift -> boundary -> traversal
    // (the sink). An absent stage contributes the empty tuple, so `kumi::cat` assembles any
    // combination.
    template<typename Bag> static constexpr auto make_view_accessor(Bag const& bag)
    {
      // The addressing origin : the `base_index` setting — `kwk::fortran_index` maps a 1-based
      // logical coordinate onto physical n - 1, `kwk::c_index` is the 0-based default. A nonzero
      // origin enters the chain as the leading `kwk::shifted_base<N>` adapter; 0 elides it.
      auto                         base_index_opt = get<kwk::base_index>(bag);
      static constexpr std::size_t origin         = []<typename M>(M const& m)
      {
        if constexpr(M::has_value)
        {
          using opt_t = std::remove_cvref_t<decltype(m.value)>;
          return static_cast<std::size_t>(opt_t {});
        }
        else return std::size_t {0};
      }(base_index_opt);

      auto const shift = []<std::size_t N>()
      {
        if constexpr(N != 0) return kumi::tuple {kwk::__::shifted_base_t<N> {}};
        else return kumi::tuple<> {};
      }.template operator()<origin>();

      // The terminal sink : the explicit `kwk::traversal` setting when present — a parametric
      // `kwk::morton` / `kwk::hilbert` sink that reads the collection's shape, or `kwk::affine` —
      // else the affine dot product, the default of an indexable collection. The parametric sinks
      // never read the stride; the affine sink is the (pos, stride) inner product.
      auto const sink  = get<kwk::traversal>(bag).value_or(kwk::affine);

      auto const chain = kumi::cat(get<kwk::continuous>(bag).as_tuple(),
                                   shift,
                                   get<kwk::boundary>(bag).as_tuple(),
                                   kumi::tuple {sink});
      return kumi::apply(
          [](auto&&... s)
          { return kwk::pipeline<std::remove_cvref_t<decltype(s)>...>(KWK_FWD(s)...); },
          chain);
    }

    // Population of a freshly-owned region from a (memory or initializer-list) source. Dispatches
    // on the element kind : a uniform (SoD) kind fills one flat region; a product kind fills each
    // field's fiber at its bundle offset — from an IL's inner sub-lists, or (for a memory source)
    // through the single layout-aware `copy_fibers` in `memory/algorithms/copy.hpp`. The per-leaf
    // address is the bundle's single formula over the space's AXES (read with the shape) — the
    // fill takes no order argument.
    template<typename E,
             typename Storage,
             typename Bundle,
             typename Axes,
             concepts::shape Shp,
             typename Src>
    static constexpr void initialize_storage(Storage&                   storage,
                                             Bundle&                    bundle,
                                             Axes const&                ax,
                                             Shp const&                 shp,
                                             Src&                       src,
                                             std::size_t                byte_size,
                                             kwk::config::position_type count)
    {
      using src_t = std::remove_cvref_t<Src>;
      if constexpr(is_base_option_v<src_t>)
      {
        // A managed base is a region already laid out in the merged layout : the whole
        // copy is a raw byte copy (the gates made the region a leading slice of the base's —
        // a same-kind product keeps the record count, a uniform view takes a leading run).
        copy_region_bytes(storage, source_pointer(src), byte_size);
      }
      else if constexpr(kumi::concepts::product_type<E>)
      {
        if constexpr(is_initializer_list_source_v<src_t>)
        {
          // Product IL : each inner sub-list fills its own leaf's fiber. The fill goes through the
          // bundle's per-leaf address so every layout (flat SoA, interleaved AoS, nested) fills the
          // same way.
          [ & ]<std::size_t... I>(std::index_sequence<I...>)
          {
            (src.template fill_field<I>(storage.data(), bundle, ax, shp), ...);
          }(std::make_index_sequence<kumi::size_v<E>> {});
        }
        else
        {
          // Product memory source : the single layout-aware fill (`copy_fibers`) detects the
          // source's layout (a fiber-bundle of pointers, or an array of records) and writes
          // through the bundle's single leaf address, so the destination layout is irrelevant.
          copy_fibers(storage, bundle, ax, shp, source_pointer(src), count);
        }
      }
      else if constexpr(is_initializer_list_source_v<src_t>)
      {
        src.fill_uniform(reinterpret_cast<E*>(storage.data()));
      }
      else
      {
        copy_region_bytes(storage, source_pointer(src), byte_size);
      }
    }

    struct builder_t
    {
      // The single construction contract : one option bag -> one collection. A bag whose
      // `base` slot holds a COLLECTION is the managed view : the base's components are
      // re-derived as a bag (`options_of`), gated against the user's bag, and the merge of
      // the two is built — the user's settings win on conflict. The two routes are exclusive
      // at the type level (`bag_holds_collection_v`), so the deduced return type sees a
      // single `build` : a fall-through `build(bag)` would treat the base as a raw byte
      // region and deduce a different element type.
      template<typename Bag> static constexpr auto operator()(Bag const& bag)
      {
        if constexpr(bag_holds_collection_v<Bag>)
        {
          auto const& col = get<kwk::base>(bag).value.base();
          check_collection_source(col, bag);
          return build(right_merge(options_of(col), bag));
        }
        else
        {
          return build(bag);
        }
      }

      // The ordered monadic derivation : one bag -> the component pack.
      template<typename Bag> static constexpr auto build(Bag const& bag)
      {
        // The element type folds monadically : an explicit `kind`, else the source's pointee type,
        // else the callable's own return type, else `real64`. The fold is monadic end-to-end
        // (the fallback chain always lands on a value, so the final `maybe` is present) and the
        // pack carries the raw kind option (the collection reads `kind_t` off it).
        auto src                    = get<kwk::source>(bag);
        auto base                   = get<kwk::base>(bag);
        auto gen_opt                = get<kwk::callable>(bag);
        auto kind                   = get<kwk::kind>(bag)
                                          .or_else(
                                              [ & ]
                                              {
                              return src.transform(extract_source_type)
                                  .or_else(
                                      [ & ]
                                      {
                                        return gen_opt
                                            .transform(
                                                [](auto const& g)
                                                {
                                                  using G = std::remove_cvref_t<decltype(g)>;
                                                  return kwk::as<typename G::value_type>();
                                                })
                                            .or_else([] { return kwk::real64; });
                                      });
                                              })
                                          .value;

        using element_e             = typename decltype(kind)::element_type;
        constexpr bool is_product   = kumi::concepts::product_type<element_e>;

        // Shape : explicit `of_shape` ?: source shape ?: callable shape ?: the unknown
        // single-element shape. A product initializer-list source lays its leading axis over the
        // fields, so its record shape drops that field axis. A managed base never reaches here
        // (its bag carries `of_shape`, and its route rejects a byte source alongside the base).
        auto           explicit_shp = get<kwk::of_shape>(bag);
        auto           src_shape    = src.transform(
            [ & ](auto const& s)
            {
              auto as_written = shape_of(KWK_FWD(s));
              using src_t     = std::remove_cvref_t<decltype(s)>;
              if constexpr(is_initializer_list_source_v<src_t> && is_product)
                return drop_field_axis(as_written);
              else return as_written;
            });
        // The callable's `shape_of` lives in `kwk::__` (not in the option's ADL set), so it is
        // qualified explicitly.
        auto gen_shape = gen_opt.transform([](auto const& g) { return kwk::__::shape_of(g); });

        auto shp =
            explicit_shp.value_or(src_shape.value_or(gen_shape.value_or(kwk::shape {kwk::_})));

        // An initializer-list source's shape is authoritative : an explicit `of_shape` must agree
        // (literally for a uniform list; on the inner record shape for a product list).
        if constexpr(decltype(src)::has_value && decltype(explicit_shp)::has_value)
        {
          using src_t = std::remove_cvref_t<decltype(src.value)>;
          if constexpr(is_initializer_list_source_v<src_t>)
          {
            auto as_written = shape_of(src.value);
            if constexpr(is_product)
            {
              // A product list is (field x record domain) and the inner lists are FLAT : they
              // span the whole record domain, so they must match the requested shape's element
              // COUNT, not its literal form — the fill is layout-agnostic (the flat index domain
              // is routed through the axes' byte formula under whatever shape the table carries).
              if(drop_field_axis(as_written).size() != explicit_shp.value.size() ||
                 kumi::get<0>(as_written.self()) != kumi::size_v<element_e>)
                KWK_ERROR("[KWK] - initializer-list source must match the requested shape");
            }
            else if(as_written != explicit_shp.value)
              KWK_ERROR("[KWK] - initializer-list source must match the requested shape");
          }
        }

        // A product initializer-list source's leading (field) axis must equal the product kind's
        // field count.
        if constexpr(decltype(src)::has_value)
        {
          using src_t = std::remove_cvref_t<decltype(src.value)>;
          if constexpr(is_initializer_list_source_v<src_t> && is_product)
            if(kumi::get<0>(shape_of(src.value).self()) != kumi::size_v<element_e>)
              KWK_ERROR("[KWK] - initializer-list source field count must match the product kind");
        }

        auto order = get<kwk::storage_order>(bag).value_or(kwk::row_major_order);
        auto stride =
            get<kwk::of_stride>(bag).or_else([ & ] { return kwk::to_stride(shp, order); }).value;

        // The view is delegated to `make_view_accessor`; the filled region, if the
        // storage is freshly owned and a source populates it, to `initialize_storage`. What is left
        // here is the layout + storage + bundle selection over the (already-folded) element type,
        // shape and stride.
        using shapetype  = std::remove_cvref_t<decltype(shp)>;
        using stridetype = std::remove_cvref_t<decltype(stride)>;

        // The product kind's storage is a transpose of its [leaf x element] array, chosen by the
        // storage order : row-major keeps the SoA default, column-major interleaves into AoS. The
        // order (a `storage_order_option<...>` — always compile-time) is a CONSTRUCTION-TIME VALUE
        // alone : it fixes the field axis' slot (the axes' arrangement) and the bundle's byte
        // geometry, both folded into the CARRIED axes and bundle — so the collection never stores
        // the order itself. A view recovers the arrangement from its parent's axes (see
        // `make_view`), never from a stored order. No separate layout vocabulary is needed.
        using order_t    = std::remove_cvref_t<decltype(order)>;

        // The flat element count is a `position_type` fact (the element-offset domain), read from
        // the shape's extent (a `size_type`) at the single element-count boundary.
        auto count       = static_cast<kwk::config::position_type>(shp.size());
        // The view : a carried accessor (a sub-view / field view carries the parent's assembled
        // view verbatim) ?: folded from the bag's addressing settings.
        auto accessor =
            get<__::pipeline>(bag).or_else([ & ] { return make_view_accessor(bag); }).value;

        // Whether the storage is a freshly-owned region that a source must populate.
        constexpr bool owns_region = decltype(get<kwk::__::deduce_allocator>(bag))::has_value ||
                                     decltype(get<kwk::allocator>(bag))::has_value;

        // A product fill writes each leaf through the bundle's (standard) per-leaf address, but a
        // parametric read takes the curve — the two orderings disagree per leaf, so a parametric
        // product table cannot be populated : it borrows curve-ordered fibers. The uniform fill is
        // a position-preserving flat copy, so a uniform parametric table keeps the storage-order
        // source semantics.
        using accessor_t           = std::remove_cvref_t<decltype(accessor)>;
        if constexpr(accessor_t::parametric_sink && owns_region && decltype(src)::has_value &&
                     is_product)
          KWK_ERROR("[KWK] - a parametric product table cannot be populated : the per-leaf fill "
                    "is standard, the read is curve-ordered");

        // ONE construction path for every kind : `built_topology` is the value-level twin of
        // `as_topology_t` — a product kind yields the `make_bundle` bundle (one fiber per
        // flattened leaf at its SoA/AoS origin, the region sized by the space's `region_bytes`),
        // a uniform (scalar) kind yields the single bare fiber (origin 0, region `count *
        // sizeof`). A sub-view / field view carries the parent's re-based topology verbatim (a
        // borrowed region, never owned — its byte size is irrelevant, 0) : the dispatch is then
        // skipped.
        std::size_t byte_size = 0;
        auto        bundle =
            get<__::topology>(bag)
                .or_else(
                    [ & ]
                    { return __::built_topology<element_e, order_t, shapetype>(byte_size, count); })
                .value;
        // The axes are a property of the space, stored in the component pack — never rebuilt at
        // the read site : a field view (or a sub-view of one) keeps the parent's axes carried in
        // the bag (a leaf-only kind cannot re-derive the parent's multi-leaf record geometry),
        // every other space derives them from its (kind, shape, order) once, here.
        auto space_axes =
            get<__::axes>(bag)
                .or_else([ & ] { return kwk::__::axes_of<element_e, shapetype, order_t> {}; })
                .value;

        // The single assembly of the component pack, split by the space's value source : a
        // function-backed space (a `callable` option in the bag) owns no storage at all — the
        // callable option IS the value sink, so no storage is ever made; an associative space
        // keeps the (writable) memory storage beside the finder that addresses it; a plain
        // indexable space is the memory pack alone. Every pack carries the space's axes — derived
        // above, kept from the parent by a field view (a leaf-only kind cannot re-derive the
        // parent's multi-leaf record geometry). The finder slot marks an associative space, so
        // one check.
        if constexpr(decltype(gen_opt)::has_value)
        {
          // Function-backed : the callable option IS the value sink — the pack has no storage
          // slot at all (a separate one would duplicate the empty base and make the
          // `->storage()` / `->generator()` lookups ambiguous).
          return kwk::collection {
              kwk::layout {shp, stride},
              KWK_FWD(bundle),
              KWK_FWD(space_axes),
              KWK_FWD(accessor),
              gen_opt.value,
              KWK_FWD(kind)
          };
        }
        else
        {
          // Memory-backed : make the storage the bag's source selects, fill it when the region is
          // freshly owned from a source (a built table, never a view), then assemble the pack.
          // A borrowed view over a per-field pointer source anchors its single region at the
          // first field's pointer — gate the remaining fields' canonicality before the anchor
          // is taken (an owning table copies instead, so its pointers may live anywhere).
          if constexpr(!owns_region && is_product && decltype(src)::has_value)
            if constexpr(kumi::concepts::product_type<decltype(source_pointer(src.value))>)
              check_pointer_source(bundle, source_pointer(src.value));
          auto storage = make_storage<element_e, shapetype, stridetype, order_t>(bag, byte_size);

          // The fill (a freshly-owned region from a source or a managed base — a built table,
          // never a view) lays the source out through the space's AXES — the value the pack
          // stores, the same axes the read site computes the byte step from. A managed base — a
          // region already laid out in the merged layout — is the raw byte copy in
          // `initialize_storage`, sourced from the bag's `base` slot (no `source` slot exists in
          // a managed bag, and a byte source may ride a non-managed bag only).
          if constexpr(owns_region && (decltype(base)::has_value || decltype(src)::has_value))
          {
            if constexpr(decltype(base)::has_value)
              initialize_storage<element_e>(
                  storage, bundle, space_axes, shp, base.value, byte_size, count);
            else
              initialize_storage<element_e>(
                  storage, bundle, space_axes, shp, src.value, byte_size, count);
          }

          auto finder = get<kwk::finder>(bag);
          if constexpr(decltype(finder)::has_value)
          {
            // Associative : the finder is the addressing stage beside the (writable) memory
            // storage.
            return kwk::collection {
                KWK_FWD(storage),
                kwk::layout {shp, stride},
                KWK_FWD(bundle),
                KWK_FWD(space_axes),
                KWK_FWD(accessor),
                finder.value,
                KWK_FWD(kind)
            };
          }
          else
          {
            // Indexable memory : the plain pack — built tables and sub-views alike, with the
            // field view's kept parent axes in place of the derived ones.
            return kwk::collection {
                KWK_FWD(storage),
                kwk::layout {shp, stride},
                KWK_FWD(bundle),
                KWK_FWD(space_axes),
                KWK_FWD(accessor),
                KWK_FWD(kind)
            };
          }
        }
      }
    };
  }

  //====================================================================================================================
  /**
    @ingroup container
    @brief The single construction authority for every KIWAKU collection

    Folds an option bag into a concrete `kwk::collection` : the element kind (explicit
    `kwk::as<K>`, else the source's pointee, else the callable's return type, else
    `kwk::real64`), the shape (explicit `kwk::of_shape`, else the source's, else the callable's,
    else the unknown single-element shape), the stride (explicit `kwk::of_stride`, else the
    canonical `kwk::storage_order`-derived one), the accessor pipeline, the topology bundle and
    the value backend — a `kwk::callable` packs the function-backed value sink with no storage at
    all; otherwise the storage (borrowed, or a freshly owned region when a `kwk::table` /
    `kwk::allocator` deduced one).

    The three space factories — `kwk::table` (allocation), `kwk::view` (non-owning) and
    `kwk::generator` (function-backed) — plus every sub-view builder, all route through it, so a
    collection's component pack is assembled in exactly one place.

    ## Example:
    @include doc/container.cpp
  **/
  //====================================================================================================================
  inline constexpr __::builder_t builder {};

  //====================================================================================================================
  // Re-attach a fresh component to a built bag : the parent's carried components
  // (kind / order / topology / pipeline) ride a sub-view's bag unchanged, and the sub-view
  // re-adds the value source it needs — a callable or finder option produced HERE (a fresh
  // id-instance carried verbatim by the new options), never a re-assembly of the parent's folded
  // settings.
  //====================================================================================================================
  template<int Flags, typename Values, typename F>
  constexpr auto with_option(kwk::options<Flags, Values> const& bag, F&& f)
  {
    return kumi::apply([ & ](auto const&... fs) { return kwk::options {fs..., KWK_FWD(f)}; },
                       static_cast<Values const&>(bag));
  }

  // The shared re-wrap of a function-backed sub-view : the slice shift rides the packed callable
  // as a carried value (an `offset_callable` re-basing every read onto the parent's flat domain) —
  // the one re-pointing a function-backed space has. A function template (not a lambda) so the
  // re-wrap is only instantiated where a branch actually calls it : a storage-backed pack never
  // names `->generator()`.
  template<typename Self, typename Bag>
  constexpr auto
  function_backed_view(Self& self, Bag const& bag, kwk::config::position_type offset_elements)
  {
    using C = std::remove_cvref_t<decltype(self->generator())>;
    return kwk::builder(with_option(
        bag, kwk::callable = __::offset_callable<C> {self->generator(), offset_elements}));
  }

  //====================================================================================================================
  // Sub-view construction (declared in `collection.hpp`) : ONE factory — the sub-view is rebuilt
  // by `kwk::builder` from an option bag. The parent's kind / order / accessor ride the bag
  // verbatim, the shape / stride are explicit, and the storage is a re-pointed borrow of the
  // parent's region (the source is just the re-pointed `.data()` pointer).
  //
  // The sub-view's AXES are stored in its pack (a property of the space, never rebuilt at the
  // read site) : a product or scalar space re-derives them from its (kind, NEW shape, order) —
  // the block pitch rides the shape the sub-view reads against — and a field view (or a sub-view
  // of one) keeps the parent's axes verbatim, the one kept readout (a leaf-only kind cannot
  // re-derive the parent's multi-leaf record geometry).
  //
  // For a PRODUCT space the parent's per-leaf origins are re-based in the carried bundle (the
  // slice shift is computed in the PARENT's own axes — `AxesT::leaf_step<I, ShpT>`, the nested
  // per-leaf readout; the storage base does not move). For a UNIFORM space the storage base
  // itself is re-pointed by the space's own axes over the PARENT's shape — the per-leaf readout
  // at the view's own leaf for a field view (the nested one when the record is itself nested),
  // the single-`W` walk with the space's own element size for a scalar space. The topology rides
  // the bag in the field-view case (the bare fiber at origin 0 carries the field's leaf index —
  // part of the kept readout information, never re-derived), and is re-derived by the dispatch
  // for a scalar space. A function-backed space carries no pointer : its bag has no source, the
  // slice shift rides the packed callable as an `offset_callable` offset (the one re-pointing a
  // function-backed space has), and the callable terminal is the value sink.
  template<typename... Opts>
  template<typename Self, typename NewShape, typename NewStride>
  [[nodiscard]] constexpr auto
  collection<Opts...>::make_view(this Self&                 self,
                                 NewShape const&            shp,
                                 NewStride const&           strd,
                                 kwk::config::position_type offset_elements)
  {
    // A sub-view re-bases the parent's curve into a row-major block and re-runs it over the
    // (reduced) sub-shape : the curve over the sub-shape is not the parent's curve restricted to
    // the slice, so a parametric collection cannot be sliced. A field view keeps the full shape
    // and stays sound. `accessor_t` is the class's alias for the carried accessor's type.
    if constexpr(accessor_t::parametric_sink)
      KWK_ERROR("[KWK] - a parametric traversal cannot be sliced : the curve over the sub-shape "
                "is not the parent's curve restricted to the slice");

    if constexpr(kumi::concepts::product_type<typename impl_type::kind_t>)
    {
      using KindT            = impl_type::kind_t;
      using AxesT            = std::remove_cvref_t<decltype(self->axes())>;
      using ShpT             = std::remove_cvref_t<decltype(self->shape())>;
      // The sub-view inherits the parent's ARRANGEMENT (a view never changes the order) : the
      // storage order is recovered from the parent's axes' field slot, so the sub-view re-derives
      // its own axes from its (kind, new shape, arrangement) with no stored order — the block
      // pitch rides the shape the sub-view reads against.
      using OrderT           = kwk::__::arrangement_order<AxesT>;
      auto const new_axes    = kwk::__::axes_of<KindT, NewShape, OrderT> {};
      // The slice shift of leaf `I` is computed in the PARENT's own axes (`AxesT::leaf_step<I,
      // ShpT>`, the nested per-leaf readout — byte-identical to the single-`W` `step` for a flat
      // record), then absorbed into the leaf's re-based origin.
      auto       new_offsets = [ & ]<std::size_t... I>(std::index_sequence<I...>)
      {
        return kumi::tuple {(kumi::get<I>(self->topology()).offset() +
                             AxesT::template leaf_step<I, ShpT>(offset_elements))...};
      }(std::make_index_sequence<kwk::__::leaf_count_v<KindT>> {});
      // The sub-view only re-bases the per-field origins : a re-based origin (parent origin +
      // slice shift) is a runtime value, so every leaf's offset is the wildcard (a stored
      // origin). The re-derived axes ride the bag as the sub-view's stored property.
      auto new_bundle = [ & ]<std::size_t... I>(std::index_sequence<I...>)
      {
        return kwk::bundle<KindT,
                           kwk::fiber_t<kumi::element_t<I, kwk::__::leaves_t<KindT>>, kwk::_>...> {
            kumi::get<I>(new_offsets)...};
      }(std::make_index_sequence<kwk::__::leaf_count_v<KindT>> {});

      if constexpr(requires { self->storage().data(); })
      {
        // A memory-backed space re-points the borrowed region (a storage slot is never paired
        // with a callable, so the only possible re-attach here is the finder's).
        auto const opts = kwk::options {kwk::source    = self->storage().data(),
                                        kwk::of_shape  = shp,
                                        kwk::of_stride = strd,
                                        kwk::kind      = self->kind(),
                                        __::axes       = new_axes,
                                        __::topology   = KWK_FWD(new_bundle),
                                        __::pipeline   = self->accessor()};
        if constexpr(requires { self->finder(); })
          return kwk::builder(with_option(opts, kwk::finder = self->finder()));
        else return kwk::builder(opts);
      }
      else
      {
        // Function-backed : no pointer to re-point — the re-based bundle rides the bag, the slice
        // shift the packed callable (the shared re-wrap).
        auto const opts = kwk::options {kwk::of_shape  = shp,
                                        kwk::of_stride = strd,
                                        kwk::kind      = self->kind(),
                                        __::axes       = new_axes,
                                        __::topology   = KWK_FWD(new_bundle),
                                        __::pipeline   = self->accessor()};
        return function_backed_view(self, opts, offset_elements);
      }
    }
    else
    {
      // The uniform storage re-point is the space's OWN axes over the PARENT's shape : the
      // per-leaf readout at the view's topology fiber's leaf index for a field view (the nested
      // one when the parent's record is itself nested — the leaf index the fiber carries is what
      // names it, and byte-identical to the single-`W` walk with the view's own element size
      // otherwise), the single-`W` walk with the space's own element size for a scalar space.
      // Every space stores its axes in its pack — the space's property, never rebuilt at the read
      // site. A scalar space stores exactly `axes_of<kind, shape, order>`, so a sub-view
      // re-derives them over its NEW shape and stores the result; a field view (or a sub-view of
      // one) stores the PARENT's axes — a leaf-only kind cannot re-derive the parent's multi-leaf
      // record geometry — and the type test is the discriminator (the parent's axes carry the
      // record kind and the field axis; a leaf's own derivation cannot). The topology rides the
      // bag in the field-view case (the fiber's leaf index is kept readout information) and is
      // re-derived by the dispatch for a scalar space.
      using KindT     = impl_type::kind_t;
      using AxesT     = std::remove_cvref_t<decltype(self->axes())>;
      using ShpT      = std::remove_cvref_t<decltype(self->shape())>;
      using TopologyT = std::remove_cvref_t<decltype(self->topology())>;
      // A uniform (leaf-only) kind carries no field axis : the storage order is PROVABLY
      // irrelevant to its axes (no field slot to place), so the sub-view re-derives them from its
      // (kind, shape) with any order — the SoA default. A field view (or a sub-view of one) keeps
      // the PARENT's axes verbatim (the discriminator below).
      using OrderT    = kwk::__::soa_order_t;
      constexpr bool keeps_parent_axes =
          !std::is_same_v<AxesT, kwk::__::axes_of<KindT, ShpT, OrderT>>;
      using new_axes_t =
          __::conditional_t<keeps_parent_axes, AxesT, kwk::__::axes_of<KindT, NewShape, OrderT>>;
      auto const new_axes = new_axes_t {};
      // The rebase shift, in the PARENT's own axes over the PARENT's shape : a field view (or a
      // sub-view of one) takes the per-leaf readout at its topology fiber's leaf index — the
      // nested readout when the record is itself nested, byte-identical to the single-`W` walk
      // with the view's own element size otherwise (the fiber paces exactly that leaf). A scalar
      // space takes the single-`W` walk with its own element size (no record to descend into).
      auto const shift    = [ & ]
      {
        if constexpr(keeps_parent_axes)
          return AxesT::template leaf_step<TopologyT::leaf_index, ShpT>(offset_elements);
        else return AxesT::template step<ShpT>(offset_elements, sizeof(KindT));
      }();
      if constexpr(keeps_parent_axes)
      {
        // A field view (or a sub-view of one) : the parent's axes are KEPT, and the topology
        // (the bare fiber at origin 0) rides the bag verbatim — its leaf index is part of the
        // kept readout information (a re-derivation would lose it). A field view always borrows
        // a region, so the re-pointed source is present (and no callable rides a storage slot).
        auto const opts = kwk::options {kwk::source    = self->storage().data() + shift,
                                        kwk::of_shape  = shp,
                                        kwk::of_stride = strd,
                                        kwk::kind      = self->kind(),
                                        __::axes       = new_axes,
                                        __::topology   = KWK_FWD(self->topology()),
                                        __::pipeline   = self->accessor()};
        return kwk::builder(opts);
      }
      else if constexpr(requires { self->storage().data(); })
      {
        // A scalar space : the axes are re-derived over the sub-view's new shape (the bare fiber
        // at origin 0 is re-derived by the dispatch).
        auto const opts = kwk::options {kwk::source    = self->storage().data() + shift,
                                        kwk::of_shape  = shp,
                                        kwk::of_stride = strd,
                                        kwk::kind      = self->kind(),
                                        __::axes       = new_axes,
                                        __::pipeline   = self->accessor()};
        if constexpr(requires { self->finder(); })
          return kwk::builder(with_option(opts, kwk::finder = self->finder()));
        else return kwk::builder(opts);
      }
      else
      {
        // Function-backed : no pointer to re-point — the topology is re-derived by the dispatch,
        // the slice shift rides the packed callable (the shared re-wrap).
        auto const opts = kwk::options {kwk::of_shape  = shp,
                                        kwk::of_stride = strd,
                                        kwk::kind      = self->kind(),
                                        __::axes       = new_axes,
                                        __::pipeline   = self->accessor()};
        return function_backed_view(self, opts, offset_elements);
      }
    }
  }

  //====================================================================================================================
  // Field views (declared in `collection.hpp`) : ONE factory — field `I` of a product (record)
  // kind is rebuilt by `kwk::builder` over the shared region, re-pointed to the field's fiber
  // origin, with the field's own (leaf-only) kind. The field view KEEPS the PARENT's axes whole
  // — `axes()`, read off the parent's axes (a leaf-only kind cannot re-derive the parent's
  // multi-leaf geometry) : the one kept readout of the field view's pack. Its topology is the
  // bare fiber at origin 0 CARRYING THE FIELD'S LEAF INDEX — built HERE, the one site that names
  // the index (a one-fiber space is a fiber, never a bundle), never re-derived by the dispatch
  // (which would lose it) : the fiber's read routes through the axes' per-leaf readout at that
  // leaf, the nested one when the parent's record is itself nested.
  // ONE forwarding template : the body only reads through `collec` and builds a new space, so
  // the value category plays no role — const-ness flows through the read members (a const
  // collection yields a read-only field view, as before). The `collection` constraint keeps this
  // factory out of the overload set of the other `kwk::get` (the shape / stride / bundle
  // element accessors), which a bare forwarding reference would otherwise shadow.
  template<std::size_t I, typename C>
    requires concepts::collection<std::remove_cvref_t<C>>
  [[nodiscard]] constexpr auto get(C&& collec)
  {
    using record_t  = value_type<std::remove_cvref_t<C>>;
    using field_t   = kumi::element_t<I, kwk::__::leaves_t<record_t>>;
    auto       off  = static_cast<std::size_t>(kwk::get<I>(collec->topology()).offset());
    auto const opts = kwk::options {kwk::source    = collec->storage().data() + off,
                                    kwk::of_shape  = collec->shape(),
                                    kwk::of_stride = collec->stride(),
                                    kwk::kind      = kwk::as<field_t>(),
                                    __::axes       = collec->axes(),
                                    __::topology   = kwk::fiber_t<field_t, 0, I> {},
                                    __::pipeline   = collec->accessor()};
    // A function-backed pack has no `storage()` to re-point, so `get<I>` cannot form a field view
    // over one : the name lookup above fails first (the known limitation of the projection
    // wrapper, which would be the future fix).
    return kwk::builder(opts);
  }
}
