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
#include <kiwaku/detail/type_traits.hpp>
#include <kiwaku/settings/accessor.hpp>
#include <kiwaku/settings/allocator.hpp>
#include <kiwaku/settings/callable.hpp>
#include <kiwaku/settings/kind.hpp>
#include <kiwaku/settings/layout.hpp>
#include <kiwaku/settings/options.hpp>
#include <kiwaku/settings/source.hpp>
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
    // Forward declaration : `config::preprocess_source` (above) names it in a qualified
    // template-id.
    template<kwk::__::collection_like C> struct collection_source_option;
  }

  namespace config
  {
    // A collection is a source in its own right : the option holds the collection itself (a
    // shallow, pointer-level copy — no deep copy) so a `kwk::view` / `kwk::table` built from it
    // derives its bag from the collection's own components (kind, the storage order recovered
    // from its stored layout, shape, the whole accessor pipeline) instead of re-stating them.
    // Only our own collections qualify : the by-pointer holder below needs the collection's
    // public accessors, which no foreign type provides. A function-backed (generator)
    // collection is a source too — it owns no addressable storage, so the built view stays
    // function-backed and a built table fills its fresh region from the callable.
    template<typename T>
      requires(kwk::__::collection_like<std::remove_cvref_t<T>>)
    struct preprocess_source<T>
    {
      template<typename Col> static constexpr auto from(Col&& col)
      {
        return kwk::__::collection_source_option<std::remove_reference_t<Col>> {&col};
      }
    };

    // Pass-through : an already-formed collection source option is carried as-is (a
    // `collection_bag` re-pointing re-emits the held collection through the same `source` slot).
    template<kwk::__::collection_like C> struct preprocess_source<__::collection_source_option<C>>
    {
      template<typename Opt> static constexpr auto from(Opt&& opt) { return KWK_FWD(opt); }
    };
  }

  namespace __
  {
    // A collection carried as a source option. `C` is the collection type *with its constness* :
    // the region borrowed through `data()` is read-only iff `C` is const-qualified. The
    // collection is held BY POINTER : the constructed view / table aliases its region either way
    // (a view borrows the bytes, a table copies them during construction), so the option adds no
    // lifetime of its own, and an owning (heap-blob) collection — whose copy is deleted — stays
    // a valid source.
    template<kwk::__::collection_like C> struct collection_source_option
    {
      // The held collection's own type (its constness included) : the type-level identity the
      // managed derivation keys on.
      using element_type    = C;
      using type            = collection_source_option<C>;
      using identifier_type = source_id;
      using label_type      = kumi::str;

      static constexpr label_type              label() { return kumi::str {"Source"}; }

      template<typename Self> constexpr auto&& operator()(this Self&& self, identifier_type const&)
      {
        using fwd_t = __::copy_cvref_t<Self, collection_source_option>;
        return std::forward_like<Self>(static_cast<fwd_t&>(self));
      }

      // The single member read of the option : the held collection, its constness `C`'s
      // (independent of the option object's constness — the option is read through a const
      // reference in the builder, but a mutable collection still borrows a writable region).
      // The builder goes through this accessor alone — `col_` is only ever read here.
      constexpr C& collection() const noexcept { return *col_; }

      C*           col_;
    };

    // The identifier a slot names (its `identifier_type`) : the single fact the option protocol
    // keys its routing on. A void (an absent slot) names no identifier.
    template<typename T> struct slot_id_of_t
    {
      using type = typename std::remove_cvref_t<T>::identifier_type;
    };
    template<> struct slot_id_of_t<void>
    {
      using type = void;
    };
    template<typename T> using slot_id_of = typename slot_id_of_t<std::remove_cvref_t<T>>::type;

    // The option that holds a collection (as opposed to the byte-region source options) : the
    // `source` identifier plus the `collection()` accessor that only a collection option names.
    // A byte-region source (a pointer / array / range / IL option) names `source_id` too, but
    // exposes no `collection()`, so the accessor requirement is the discriminator. A void (an
    // absent slot) is not a collection source.
    template<typename T>
    concept is_collection_source_option =
        std::is_same_v<slot_id_of<T>, source_id> && requires(T const& t) { t.collection(); };

    // The sub-view offset field : the default-wrapped `kumi::field<offset_id, T>`, recognized by
    // its identifier alone (no other option names `offset_id`).
    template<typename O>
    concept is_offset_field = std::is_same_v<slot_id_of<O>, offset_id>;

    // The (empty) value carrier of a type : the type-level source routing below reads the bag's
    // slots as TYPES (the `valid_options` factory constraint, the builder's
    // `bag_holds_collection` routing), and a constexpr function / `kumi::fold_left` carries
    // values only — a type travels as a value of this empty wrapper, read back off its `type`.
    template<typename T> struct type_value
    {
      using type = T;
    };

    // ── Collection sources : a collection as the source of a view / table ───────────────────
    //
    // A collection IS a source (`kwk::source = my_collection` — the only route to a view /
    // table over a collection) : the option holds the collection itself (a shallow, pointer-
    // level `__::collection_source_option`), and `collection_bag` re-expresses it as a plain
    // option bag — the collection's kind, the storage order RECOVERED from its stored layout
    // (`source_order_of`), its shape, and its OWN accessor (the whole pipeline verbatim, the
    // one value that carries its entire addressing mode) — then the builder merges that bag
    // under the user's bag (`right_merge`, the user wins) and builds the result with the single
    // `build` derivation. The user may override only what is compatible : a shape whose region
    // fits the collection's, an explicit canonical stride, the collection's own kind and
    // recovered order, the whole pipeline (a `kwk::__::pipeline` field — the only way to change
    // its addressing), and an `offset` — a flat element position that anchors the built space
    // at a point of the collection's region (a sub-view / sub-table). A single stage is not
    // patchable over a collection : the pipeline rides verbatim, so there is no stage slot to
    // replace.
    //
    // The value source is re-pointed at the built region : a storage-backed collection
    // re-points its data (a uniform space shifts the base itself, a product re-bases its
    // per-leaf origins in the carried bundle), a function-backed collection stays
    // function-backed (a view keeps the callable — re-wrapped in an `offset_callable` when the
    // offset is non-zero — and a table fills its fresh region from it). Everything the builder
    // reads of the collection goes through the collection's public interface (`collection()`
    // on the option, the collection's own member access behind it). A byte region — the
    // pointer / array / range / IL sources — is a different value of the same `source` slot.
    //
    // The storage order is never a user-facing input for a collection source : the collection
    // stores no order (it is a construction-time fact, folded into the carried axes and
    // bundle), so the recovered order is a product's stored arrangement or a scalar's
    // (shape, stride) readout.
    //
    // A `static_assert` in the builder body is a hard error even in a SFINAE context (the
    // factory's deduced return type forces the body to instantiate inside a `requires`
    // expression), so the type-level compatibility of a collection source with the user's
    // option fields is a TRAIT : the `view_type` / `table_type` factories constrain their
    // signature with it (`__::valid_options`), and an incompatible bag is simply not
    // constructible. The runtime residuals — a canonical stride, a dynamic-shape region fit,
    // an offset that runs past the region, a canonical user stride — stay in
    // `check_collection_source` (KWK_ERROR).

    // NOTE : GCC 16 misclassifies a dependent nested name written DIRECTLY in a template
    // argument list as a value ("type/value mismatch ... expected a type"), so every such
    // name below is first introduced through a plain `using` alias and only the simple
    // alias ever enters a template argument.

    // The value type a bag's `source` slot holds (void when the slot is absent) : read
    // off the slot's `maybe` binder's held value without naming the absent slot's `.value` (a
    // source-less bag is a `maybe<void>` with no value member).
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

    // Whether the collection KEEPS THE PARENT'S multi-leaf axes whole (a field view, or a
    // sub-view of one) : a leaf-only kind cannot re-derive that record geometry, so the
    // sub-view carries the parent's axes verbatim (its leaf index is kept readout
    // information). The type test is the discriminator : a plain scalar space's axes ARE
    // `axes_of<its kind, its shape, any order>` (a uniform kind has no field slot, so the
    // order is provably irrelevant), a field view's are not.
    template<kwk::__::collection_like C>
    inline constexpr bool keeps_parent_axes_v = []()
    {
      using kind_t  = source_components<C>::kind_t;
      using shape_t = source_components<C>::shape_t;
      using axes_t  = source_components<C>::axes_t;
      return !std::is_same_v<axes_t, kwk::__::axes_of<kind_t, shape_t, kwk::__::soa_order_t>>;
    }();

    // The storage order the collection source is laid out in, recovered from its stored layout :
    //  - a product source carries its arrangement in its stored axes — the field axis' slot
    //    names it exactly (`arrangement_order`, the same recovery a sub-view uses) ;
    //  - a scalar source's order is read off its (shape, stride) : the canonical order whose
    //    stride matches — row-major when both match (a 1-D source, where the order is
    //    unobservable) or the shape is dynamic (the match defers to the runtime check in
    //    `check_collection_source`). A static source whose stride matches no canonical order
    //    yields `no_match_order` : the source is non-canonical and the factory constraint
    //    rejects it (SFINAE-soft).
    struct no_match_order
    {
    };

    // The stride-match comparison : the canonical stride of `Shp` under `Ord` equals `Str`.
    // Formed only when the order is a real order and the (shape, stride) pair is fully static :
    // the default (no match) is the answer otherwise, no expression formed. The single
    // comparison primitive behind both `canonical_stride_order` and `source_canonical`.
    template<typename Shp, typename Str, typename Ord>
    static constexpr bool canonical_stride_match() noexcept
    {
      if constexpr(std::is_same_v<Ord, no_match_order> || !concepts::fully_static<Shp> ||
                   !concepts::fully_static<Str>)
        return false;
      else return (kwk::to_stride(Shp {}, Ord {}) == Str {});
    }

    // The canonical-order match of a (shape, stride) pair : row-major first (the default — it
    // also answers a 1-D shape, where row and column match, and a dynamic pair, where the
    // runtime check in `check_collection_source` decides), column-major second,
    // `no_match_order` when a fully static pair matches neither.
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
      using product_t = arrangement_order<axes_t>;

      using type      = __::conditional_t<kumi::concepts::product_type<kind_t>,
                                          product_t,
                                          typename canonical_stride_order<shape_t, stride_t>::type>;
    };
    template<kwk::__::collection_like C>
    using source_order_of_t = typename source_order_of<C>::type;

    // The storage-order constant of a recovered order type : the presets share their types
    // (`soa_order` is `row_major_order`, `aos_order` is `column_major_order`), so the three
    // arrangement types name every recovered order. A `no_match_order` here means the source
    // slipped past the factory constraint (a direct `kwk::builder` call) — a hard error with
    // the message the runtime check would throw.
    template<typename Order> constexpr auto order_constant() noexcept
    {
      static_assert(!std::same_as<Order, no_match_order>,
                    "[KWK] - a view / table over a collection source requires the source laid "
                    "out in its canonical stride (re-lay it out, or slice it)");
      if constexpr(std::same_as<Order, kwk::__::soa_order_t>) return kwk::soa_order;
      else if constexpr(std::same_as<Order, kwk::__::aos_order_t>) return kwk::aos_order;
      else return kwk::aosoa_order;
    }

    // The region fit of a required region (laid out by `ReqAxes` over `ReqShp`, `req_count`
    // elements) against a source region (laid out by `BaseAxes` over `BaseShp`, `base_count`
    // elements) : the required region's bytes against the source's, and the fit — never more
    // bytes than the source, and for a product kind an EXACT byte match when `Exact` (the
    // source's record count is kept, the byte copy paces the leaf blocks on it) : a re-based
    // product (an `offset` present) is fit-only, the per-leaf fill / borrow handling the
    // sub-count. The one shared computation of the type-level `region_fit` gate (which reads
    // `fits`) and the runtime backstop in `check_collection_source` (which reads `required` /
    // `available` to keep its two distinct messages).
    struct region_fit_result
    {
      std::size_t required;
      std::size_t available;
      bool        fits;
    };
    template<typename Kind,
             typename ReqAxes,
             typename ReqShp,
             typename BaseAxes,
             typename BaseShp,
             bool Exact = true>
    static constexpr region_fit_result region_fit_of(kwk::config::position_type req_count,
                                                     kwk::config::position_type base_count) noexcept
    {
      std::size_t const required  = ReqAxes::template region_bytes<ReqShp>(req_count);
      std::size_t const available = BaseAxes::template region_bytes<BaseShp>(base_count);
      return {required,
              available,
              required <= available &&
                  (!kumi::concepts::product_type<Kind> || !Exact || required == available)};
    }

    // The region fit of the merged shape over the source's region, anchored at the origin. A
    // shape with a dynamic extent defers to the runtime check in `check_collection_source`; a
    // fully static pair is decided here.
    template<kwk::__::collection_like C, typename Shp, bool Exact = true>
    static constexpr bool region_fit() noexcept
    {
      using kind_t    = source_components<C>::kind_t;
      using order_t   = source_order_of_t<C>;
      using shape_t   = source_components<C>::shape_t;
      using req_axes  = kwk::__::axes_of<kind_t, Shp, order_t>;
      // The source's own byte geometry : its derived (kind, shape, order) axes — the kept axes
      // for every source except a field view, which keeps the PARENT's multi-leaf axes whole
      // (a leaf-only kind cannot re-derive that record geometry). The runtime twin in
      // `check_collection_source` measures the same fact.
      using base_axes = kwk::__::axes_of<kind_t, shape_t, order_t>;

      if constexpr(!concepts::fully_static<Shp> || !concepts::fully_static<shape_t>) return true;
      else
        return region_fit_of<kind_t, req_axes, Shp, base_axes, shape_t, Exact>(
                   static_cast<kwk::config::position_type>(Shp {}.size()),
                   static_cast<kwk::config::position_type>(shape_t {}.size()))
            .fits;
    }

    // A source is canonical when its stored stride is the canonical one for its recovered order.
    // A static source is decided here (type-level) ; an undecidable source (a dynamic shape or
    // stride) defers to the runtime check in `check_collection_source`.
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

    // The value a slot carries : a bare option is its own value, but a slot stored wrapped in a
    // `kumi::field` (the finder / base_index / traversal / continuous settings) carries the
    // field's payload (a `kumi::field` is the only slot type naming an `inner_type`). The read
    // is a function, not a `conditional_t` alias : `conditional_t` forms both branches as
    // template arguments, so it would name the `inner_type` of an unwrapped slot and hard-fail.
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

    // One user option field against the collection source : the ALLOWLIST of the fields a view /
    // table may carry alongside the source, each on its own terms —
    //   + `kwk::source`       : the source itself (its compatibility is `fresh_source`'s) ;
    //   + `kwk::offset`       : the flat element anchor of the sub-view / sub-table (a rebase) ;
    //   + `kwk::of_shape`     : the region must fit the source's, and only over a FLAT,
    //                           non-parametric source (one contiguous, canonically-strided
    //                           region — the curve over a re-shaped parametric source is not the
    //                           source's curve restricted to the slice) ; a re-based product
    //                           (an `offset` present) is fit-only, a non-re-based product keeps
    //                           its record count (exact match) ;
    //   + `kwk::of_stride`    : the canonical stride for the recovered order (the runtime
    //                           backstop in `check_collection_source` decides the dynamic case) ;
    //   + `kwk::as<K>`        : the source's own kind ;
    //   + `kwk::storage_order` : the source's recovered order ;
    //   + `kwk::__::pipeline` : the WHOLE pipeline replaced verbatim (the one way to change the
    //                           source's addressing).
    // Every other field is rejected : a single stage (`kwk::boundary` / `kwk::traversal` /
    // `kwk::continuous` / `kwk::base_index` — the pipeline is the unit of replacement, not a
    // stage), an addressing mode (a finder, a callable), an allocator (a view borrows, a table
    // owns through the factory's own flag).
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

      if constexpr(std::is_same_v<id_t, source_id> || std::is_same_v<id_t, offset_id> ||
                   std::is_same_v<id_t, accessor_id> || std::is_same_v<id_t, stride_id>)
        return true;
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
    // A non-collection `C` makes the helper's constraint fail : the concept is simply false.
    template<typename C, typename O, bool Rebase = true>
    concept field_ok = field_ok_of<C, O, Rebase>();

    // A collection is a FRESH source when it holds no finder (an associative source addresses
    // its region by key, not by position — a managed view derives positional addressing), its
    // topology and axes are the ones a fresh build of its (kind, recovered order, shape) gives
    // (a sliced / field-view source carries its region offset in the bundle or its kept parent
    // axes — a managed view re-derives them from the region start, so those sources stay on
    // `inner_view` / `get<I>` / the slicer), and its layout is canonical. The pipeline is NOT
    // part of the check : it rides the merged bag verbatim.
    template<kwk::__::collection_like C> static constexpr bool fresh_source_of() noexcept
    {
      using kind_t       = source_components<C>::kind_t;
      using shape_t      = source_components<C>::shape_t;
      using axes_t       = source_components<C>::axes_t;
      using topo_t       = source_components<C>::topo_t;
      using order_t      = source_order_of_t<C>;
      using fresh_axes_t = kwk::__::axes_of<kind_t, shape_t, order_t>;
      using fresh_topo_t = kwk::as_topology_t<kind_t, order_t, shape_t>;

      return !requires { std::declval<C const&>()->finder(); } &&
             std::same_as<topo_t, fresh_topo_t> && std::same_as<axes_t, fresh_axes_t> &&
             source_canonical<C>;
    }
    // A non-collection `C` makes the helper's constraint fail : the concept is simply false.
    template<typename C>
    concept fresh_source = fresh_source_of<C>();

    // The collection a field holds as a source (void for every non-collection-source field) : a
    // `collection_source_option` names its held collection as `element_type`. Function-form, not
    // a `conditional_t` alias : the branch naming `element_type` must not be formed for a wrapped
    // non-collection-source slot — a `kumi::field` wrapper names no `element_type` of its own.
    template<typename O> static constexpr auto source_of_of()
    {
      if constexpr(is_collection_source_option<O>)
        return type_value<typename std::remove_cvref_t<O>::element_type> {};
      else return type_value<void> {};
    }
    template<typename O>
    using source_of_t = typename std::remove_cvref_t<decltype(source_of_of<O>())>::type;

    // The collection the pack's source slot holds (void when the pack carries no collection
    // source) : a left fold over the per-field sources, the non-void operand winning (a void is
    // the identity). `kumi::fold_left` because the accumulator's type evolves (void -> C on the
    // first non-void source) : each step re-deduces the carried value.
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

    // A pack of option fields (a factory's argument list) : compatible when it carries no
    // collection source, or (carrying one) when the source is a fresh source and every field is
    // on the source's allowlist. With no collection source the only restriction is an `offset`
    // field (an offset needs a collection source to anchor against — a byte region names no
    // element extent), so every other field is allowed as a plain byte-region build.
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

    // The option bag a view / table over a collection derives from the collection itself : the
    // collection's kind, the storage order recovered from its stored layout, the merged shape
    // (the user's `of_shape` ?: the collection's own), the collection's OWN accessor (the whole
    // pipeline verbatim — the one value that carries the collection's entire addressing mode),
    // the RE-POINTED value source, the finder (an associative / slicer route), and — for a
    // re-based product VIEW — the re-based per-leaf bundle and the merged axes. The user's own
    // bag is merged under it (`right_merge`, the user wins), the source field consumed (the
    // value source is re-pointed here, not the user's).
    //
    // The value source is re-pointed at the built region : a storage-backed PRODUCT keeps the
    // collection option (the region is borrowed by a view / filled per-leaf by a table, both
    // through the collection's own topology); a storage-backed SCALAR re-points its data (a byte
    // shift in the collection's own axes over its own shape, when re-based); a FUNCTION-BACKED
    // collection stays function-backed (a view keeps the callable — re-wrapped in an
    // `offset_callable` when re-based — and a table fills its fresh region from it).
    template<kwk::__::collection_like Col, typename Bag>
    [[nodiscard]] constexpr auto collection_bag(Col& col, Bag const& bag)
    {
      using kind_t                     = source_components<Col>::kind_t;
      using order_t                    = source_order_of_t<Col>;
      using shape_t                    = source_components<Col>::shape_t;
      using axes_t                     = source_components<Col>::axes_t;
      using topology_t                 = source_components<Col>::topo_t;

      constexpr bool is_product        = kumi::concepts::product_type<kind_t>;
      constexpr bool function_backed   = requires { col->generator(); };
      // A field view (or a sub-view of one) carries a LEAF kind but the PARENT's multi-leaf axes
      // : a leaf-only kind cannot re-derive that record geometry, so the sub-view keeps the
      // parent's axes whole and carries the bare fiber verbatim (its leaf index is kept readout
      // information).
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
          // The re-point, in the collection's own axes over its own shape : a field view (or a
          // sub-view of one) takes the per-leaf readout at its fiber's leaf index (the nested
          // readout when the record is itself nested, byte-identical to the single-`W` walk
          // otherwise), a plain scalar space the single-`W` walk with its own element size. A
          // non-re-based sub-view shifts by nothing.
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
        if constexpr(requires { col->finder(); }) return kumi::tuple {kwk::finder = col->finder()};
        else return kumi::tuple<> {};
      }();

      // The rebase extras : for a re-based product VIEW, the per-leaf bundle is re-based (each
      // leaf's origin shifts by its `leaf_step` at the offset, computed in the collection's own
      // axes over its own shape) and the axes are re-derived over the merged shape. A table
      // re-derives its own bundle (a fresh region can't carry parent-relative origins), a scalar
      // re-derives its bare fiber.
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

      // The field-view extras : a field view (or a sub-view of one) keeps the parent's axes whole
      // and carries the bare fiber verbatim (its leaf index is kept readout information — a
      // re-derivation would lose it). A plain scalar space re-derives both from its (kind, shape,
      // order), so it carries nothing.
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

    // The RUNTIME compatibility gates for a view / table over a collection source. The
    // type-level facts (a fresh topology / axes, the static-geometry region fit, the static
    // canonicality) are a SFINAE-soft constraint on the factories (`__::valid_options`) — a
    // `static_assert` here would be a hard error even in a SFINAE context. Only the facts a
    // value decides remain :
    //  - the source is laid out in its canonical stride, where its (shape, stride) is dynamic;
    //  - a parametric source is not re-based (an `offset` present) — the curve over the
    //    sub-region is not the source's curve restricted to the slice;
    //  - the offset does not run past the source's region;
    //  - a re-based view over a blocked (AoSoA / tiled) source keeps the source's block
    //    structure (anchors on a block boundary, the window paces its blocks whole or stays
    //    inside the anchored block);
    //  - the re-based region's span (its stride's cosize) fits the source's remaining range;
    //  - the region fit, where the merged shape carries a dynamic extent (and the product
    //    record count, for a non-re-based product);
    //  - an explicit user stride is the canonical one for the merged shape.
    template<kwk::__::collection_like Col, typename Bag>
    static constexpr void check_collection_source(Col const& col, Bag const& bag)
    {
      using order_t              = source_order_of_t<Col>;
      using shape_t              = source_components<Col>::shape_t;
      using stride_t             = source_components<Col>::stride_t;
      using kind_t               = source_components<Col>::kind_t;
      using acc_t                = source_components<Col>::acc_t;
      using axes_t               = source_components<Col>::axes_t;

      constexpr bool rebase      = decltype(get<kwk::offset>(bag))::has_value;
      constexpr bool owns_region = owns_region_of<Bag>;
      auto const     off         = rebase_offset_of(bag);

      // A source whose (shape, stride) is not fully static is checked at runtime : the canonical
      // stride for its recovered order (a static source was already decided by the type-level
      // gate in `fresh_source`).
      if constexpr(!(concepts::fully_static<shape_t> && concepts::fully_static<stride_t>))
        if(col->stride() != kwk::to_stride(col->shape(), order_constant<order_t>()))
          KWK_ERROR("[KWK] - a view / table over a collection source requires the source laid out "
                    "in its canonical stride");

      // A PARAMETRIC SOURCE cannot be re-based : its curve is defined over the source's own
      // region, and the curve over the sub-region is not the source's curve restricted to the
      // slice (the slicer route rejects it here). A user-replaced pipeline (`kwk::__::pipeline`)
      // is a NEW curve over the merged region, not the source's curve riding the slice — a
      // different choice this gate does not police (a parametric PRODUCT table is caught by the
      // builder's population gate instead).
      if constexpr(acc_t::parametric_sink && rebase)
        KWK_ERROR("[KWK] - a parametric traversal cannot be offset : the curve over the sub-region "
                  "is not the source's curve restricted to the slice");

      auto const shp             = get<kwk::of_shape>(bag).value_or(col->shape());
      using shp_t                = std::remove_cvref_t<decltype(shp)>;
      constexpr bool static_geom = concepts::fully_static<shp_t> && concepts::fully_static<shape_t>;

      // The offset runs past the source's region : a flat element anchor beyond the last element.
      // The guard precedes the (unsigned) subtraction.
      auto const     source_count = static_cast<kwk::config::position_type>(col->shape().size());
      if(off > source_count)
        KWK_ERROR("[KWK] - the offset runs past the source collection's region");
      auto const available_count = source_count - off;

      // The runtime fit, two distinct checks by whether the region is re-based :
      //  - A REBASE (an `offset` present) is a sub-view : the flat indices it accesses —
      //    off + dot(c, S) for c in [0, shp) — span the view's stride's cosize over the merged
      //    shape, and that span must lie within the source's element range [off, source_count).
      //    This is a flat-element check, not a byte-region check : the elements are counted in
      //    the source's element index even when they are not contiguous in bytes (a nested /
      //    blocked layout, a field view paced through the parent's per-leaf readout). The offset
      //    is a value, not a type, so a rebase is decided here even over fully static geometry
      //    (the type-level fit compares against the source's FULL region).
      //  - A NON-REBASE with a dynamic extent is the runtime twin of the type-level `region_fit`
      //    (the shared `region_fit_of` computation) : the view's origin-anchored region must fit
      //    the source's, measured in the source's own byte geometry — its derived (kind, shape,
      //    order) axes, the kept axes for every source except a field view, which keeps the
      //    PARENT's multi-leaf axes whole (mismatched with its scalar kind). A product keeps its
      //    record count (an exact byte match).
      if constexpr(rebase)
      {
        // The accessed flat indices are off + dot(c, S) for c in [0, shp) — a span of the view's
        // stride's cosize over the merged shape (a canonical stride spans exactly shp.size(), the
        // element-count fit for the common case). A user of_stride may span more flat elements
        // than shp.size(), and nothing else bounds it against the source's remaining range.
        constexpr bool             user_stride = decltype(get<kwk::of_stride>(bag))::has_value;
        kwk::config::position_type span;
        if constexpr(user_stride)
          span =
              static_cast<kwk::config::position_type>(get<kwk::of_stride>(bag).value.cosize(shp));
        else span = static_cast<kwk::config::position_type>(shp.size());

        // A re-based VIEW over a BLOCKED source (AoSoA / tiled SoA — a product, or a field view
        // keeping the parent's blocked axes whole) re-points its base at the source's blocked
        // readout for the rebase offset, then reads the sub-region through the reading the
        // window's OWN shape carries over the source's axes. It composes only when that reading
        // matches the source's block `W` (its inner-group extent, a static fact) :
        //  - A BLOCKED window (a static shape the source's axes pace in blocks — a whole row, a
        //    grid row of tiles) paces the source's blocks whole, in order, from the anchored
        //    block : it keeps the block structure when the anchor lands on a block boundary and
        //    its inner extent IS the block (a mid-block anchor starts a block run inside the
        //    previous block, a shorter inner extent re-splits the block) — and any window size
        //    then composes, the region-fit check below bounding the tail.
        //  - A FLAT window (a dynamic window, whose shape hides the runtime block, or a static
        //    one the source's axes pace flat — a standalone tile group, whose leaf block is
        //    contiguous) walks linearly from the anchored leaf origin : valid only up to that
        //    leaf run's boundary, so the anchor's within-block position plus the window's span
        //    must not cross the block (past it the flat walk lands in the sibling field's block
        //    and misreads the records).
        // The flat (AoS / SoA) source is linear in the flat index and composes for any off, the
        // TABLE route fills through the source's own topology at the rebase offset, and a plain
        // scalar view paces its own flat axes (never blocked) — so only a blocked reading is
        // gated. The NESTED blocked reading paces the leaves through a block-length hierarchy
        // the single-`W` test cannot express, so it is left to its own (pre-existing)
        // composition, not rejected here.
        if constexpr(!owns_region && axes_t::template blocked<shape_t>() &&
                     !axes_t::template nested_blocked<shape_t>())
        {
          constexpr std::size_t W = kwk::__::innermost_extent<shape_t>();
          // A blocked window keeps the source's block structure (its inner extent is the block,
          // the anchor lands on a block boundary) ; a flat window stays inside the source block
          // the anchor lands in.
          bool const            keeps_block =
              axes_t::template blocked<shp_t>()
                  ? off % W == 0 && kwk::__::innermost_extent<shp_t>() == W
                  : static_cast<std::size_t>(off % W) + static_cast<std::size_t>(span) <= W;
          if(!keeps_block)
            KWK_ERROR("[KWK] - a re-based view over a blocked (AoSoA / tiled) source must keep the "
                      "source's block structure : a block-aligned anchor, and a window that paces "
                      "the blocks whole or stays inside the anchored block");
        }

        if(span > available_count)
          KWK_ERROR("[KWK] - the view's region does not fit the source collection's region");
      }
      else if constexpr(!static_geom)
      {
        using req_axes  = kwk::__::axes_of<kind_t, shp_t, order_t>;
        using base_axes = kwk::__::axes_of<kind_t, shape_t, order_t>;
        auto const fit  = region_fit_of<kind_t, req_axes, shp_t, base_axes, shape_t, true>(
            static_cast<kwk::config::position_type>(shp.size()), source_count);
        if(fit.required > fit.available)
          KWK_ERROR("[KWK] - the view's region does not fit the source collection's region");
        if constexpr(kumi::concepts::product_type<kind_t>)
          if(fit.required != fit.available)
            KWK_ERROR("[KWK] - a product view / table keeps the source collection's record count");
      }

      // An explicit user stride must be the canonical one for the merged shape — but only for a
      // RE-INTERPRETATION (no `offset`). A re-based sub-view (a slicer, a partial index, or an
      // explicit `offset`) carries the SLICE's own stride in `of_stride` : that stride is the
      // source's layout restricted to the slice, not a re-interpretation, so its canonicality for
      // the slice's shape is not policed here. Its SPAN is still bounded, though : the rebase fit
      // above checks the stride's cosize against the source's remaining range, so a slice stride
      // that reaches past the source is rejected there. A dynamic shape cannot be told apart from
      // the source's by type, so the `offset` (rebase) is the discriminator, not a shape
      // comparison.
      if constexpr(decltype(get<kwk::of_stride>(bag))::has_value && !rebase)
        if(get<kwk::of_stride>(bag).value != kwk::to_stride(shp, order_constant<order_t>()))
          KWK_ERROR("[KWK] - a view / table over a collection source stride must be the canonical "
                    "one for its shape");
    }
  }

  // The region a view / table built from a collection borrows : the collection's own storage
  // bytes, read through the collection's public member access — the option's `collection()`
  // accessor, then the collection's own `->storage().data()`. A function-backed collection owns
  // no storage, so the overload is simply not formed for it.
  template<kwk::__::collection_like C>
    requires(requires(C& c) { c->storage().data(); })
  constexpr auto source_pointer(__::collection_source_option<C> const& src) noexcept
  {
    return src.collection()->storage().data();
  }

  // The shape a view / table built from a collection derives : the collection's own shape (the
  // builder instantiates `src.transform(shape_of)` for every source, collection included).
  template<kwk::__::collection_like C>
  constexpr auto shape_of(__::collection_source_option<C> const& src) noexcept
  {
    return src.collection()->shape();
  }
} // namespace kwk
