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
#include <kiwaku/traits/dimension.hpp>
#include <kiwaku/traits/shape.hpp>
#include <kiwaku/utility/numeric/fixed.hpp>
#include <kiwaku/utility/layout/axes.hpp>
#include <kiwaku/utility/layout/shape.hpp>
#include <kiwaku/utility/topology/fiber.hpp>

#include <kumi/kumi.hpp>

#include <cstddef>
#include <type_traits>

namespace kwk
{
  // Forward declaration : the `__` machinery below (`as_bundle_of`) names the bundle type before
  // its definition. Pack-last parameter list, matching the definition.
  template<typename Kind, typename... Fibers> struct bundle_t;

  namespace __
  {
    // The TOPOLOGY option identifier (`topology_id`) and its `topology` constant live in
    // `topology/fiber.hpp` (the more fundamental backend, included first) : both the `bundle_t`
    // and the bare `fiber_t` identify through the SAME identifier, so the builder's
    // `get<__::topology>` finds either a product space's bundle or a scalar space's bare fiber.

    //================================================================================================================
    // Storage layout : whether a product kind is stored structure-of-arrays (SoA, the canonical
    // default), interleaved arrays-of-structures (AoS), or blocked (AoSoA). The choice is a
    // *splice* of the record axis into the ordered list of the space's spatial axes : SoA splices
    // it first (the leaf axis slowest, each field contiguous, per-fiber byte stride =
    // sizeof(leaf)), AoS splices it last (records interleaved, per-fiber byte stride = the
    // flattened record size R and origin = the leaf's offset within an interleaved record), AoSoA
    // splices it penultimate (the field run grouped into blocks over the last axis).
    //
    // There is NO bespoke layout vocabulary : the layout is the *arrangement* — the space's AXES
    // (`__::axes_t`, naming the record and the record axis' splice position) and the storage
    // order whose splice rule selects it. The order is a CONSTRUCTION-TIME VALUE, consumed into
    // the fibers' per-leaf origins — it is never a bundle type parameter, and the read takes no
    // order argument. The byte-step pattern the arrangement transposes a product kind into is the
    // space's AXES themselves (`__::axes_t`, in `utility/layout/axes.hpp`) — the single
    // `step<Shape>(index, elsize)` formula — which the read receives together with the shape. The
    // concrete storage-order types `soa_order_t` / `aos_order_t` / `aosoa_order_t` are the public
    // tags' own types (see `utility/layout/storage_order.hpp`).
    //================================================================================================================

    // The byte-geometry facts (the record size `R`, the aligned prefix fold `aligned_prefix`)
    // live in `utility/layout/axes.hpp` — the axes are the byte-world authority, and the bundle
    // reuses `aligned_prefix` for its per-leaf origins.

    //================================================================================================================
    // Shape-driven (nested) geometry — the bundle's nested read path.
    //
    // A NESTED shape over a space nests its extents — `shape{4_c, 4_c, shape{2_c, 2_c}}` is a 4x4
    // outer structure of 2x2 inner groups. The shape-side traits that classify this
    // (`is_nested_product_type_v`, `is_static_nested_v`) and the leaf-count trait (`nested_size_v`)
    // are public traits in `kiwaku/traits/product_type.hpp` ; the shape-driven READ geometry lives
    // here, in the bundle.
    //
    // The innermost nested group is ONE flat block of elements whose internal layout is the
    // space's own flat layout under the storage order, and the blocks lay back-to-back in the
    // shape's natural (C) order with a common block pitch — at any nesting depth (the inner
    // group's own internal nesting is part of that flat block). There is NO bespoke layout
    // machinery : the flat element index `k` (the inner product of the position with the threaded
    // element stride) is decomposed against the nested shape's inner group by the space's
    // BYTE WORLD (the single per-leaf `step(index, elsize)` formula), which the read receives
    // as its argument. A flat shape never engages this (every axis is an inner axis, so the
    // reading degenerates to `k·s_J`).
    //================================================================================================================

    // Byte origin of leaf `I` of a product `Kind`, for `count` elements, selected by the space's
    // AXES over `Shp` — as its VALUE FORM : a `constant<V>` when the origin is a compile-time
    // constant (a record-run record prefix, a blocked intra-block prefix, the nested readout's
    // recursive group prefix), a runtime `std::size_t` otherwise (a flat-SoA origin depends on
    // the runtime element count). Like `shape`'s `3_c` vs `5`, the static/dynamic form is a
    // property of the VALUE, not a special case of the construction : the fiber's offset NTTP
    // absorbs it (via `as_dimension_v` over this form, the shape's own extent rule) and the
    // fiber's own ctor normalizes it. ONE aligned-scan rule (`aligned_prefix`) with the per-leaf
    // element count `W` — the leaf's origin is always the aligned prefix of a `W`-element group,
    // and the three arrangements are three values of `W` (the record run `W = 1`, the blocked
    // reading `W` the shape's last flat extent, the flat walk `W = count`) :
    template<typename Kind, std::size_t I, typename Axes, concepts::shape Shp>
    constexpr auto leaf_origin(kwk::config::position_type count)
    {
      if constexpr(Axes::template nested_blocked<Shp>())
      {
        // The nested readout : the origin is the recursive group prefix over the kind's nesting,
        // a compile-time constant independent of the element count.
        return kwk::constant<nested_origin<Kind, I, block_count<Shp>() - 1, Shp>()> {};
      }
      else if constexpr(Axes::template blocked<Shp>())
      {
        // The blocked reading : `W` is a compile-time constant (the shape's last flat extent), so
        // the origin is a compile-time constant.
        constexpr std::size_t W = last_extent<Shp>();
        return kwk::constant<aligned_prefix<Kind, I>(W)> {};
      }
      else if constexpr(Axes::field_pos == Shp::flat_ndim)
      {
        // The record run : `W = 1`, a compile-time constant, so the origin is a compile-time
        // constant.
        return kwk::constant<aligned_prefix<Kind, I>(std::size_t {1})> {};
      }
      else return aligned_prefix<Kind, I>(count); // the flat walk : `W = count`, a runtime value
    }

    // Build the bundle's fiber tuple from the per-leaf origin value forms : each explicit fiber
    // type built from its own value — the SAME construction for a static and a dynamic origin,
    // the fiber's own ctor being the single normalization point (a static offset absorbs the
    // value, validated by its `follow_mapping` constraint, a dynamic one stores it). The kumi map
    // over the fiber product — a type carrier, values ignored — and the origin forms reads each
    // fiber's TYPE off the product's own element and forwards the origin to the fiber's ctor.
    template<typename Fibers, typename... Offs> constexpr auto build_bundle(Offs&&... offs)
    {
      return kumi::map(
          [ & ](auto const& fib, auto&& off)
          {
            using F = std::remove_cvref_t<decltype(fib)>;
            return F {typename F::element_type {}, KWK_FWD(off)};
          },
          Fibers {},
          kumi::tuple {KWK_FWD(offs)...});
    }

    //================================================================================================================
    // Nested proxy : accessing a product kind returns a *temporary value that mirrors the user's
    // bundle* — a tuple/record of references nested to match `Kind`'s own nesting. The bundle's
    // operator() resolves a flat depth-first tuple of per-leaf references, then `build_nested`
    // re-assembles them into the structured shape (produces a labeled record for a record kind, a
    // tuple for a tuple kind), so `auto [.., ..] = tbl[i]`, `get<I>`/`get<name>` and per-leaf
    // write-through all work on the returned value.
    //================================================================================================================
    // Compile-time count of flattened leaves consumed by elements `[0, I)` of `Parent` (0 if I ==
    // 0) : the kumi fold of `leaf_count_v` over the value product of the first `I` elements'
    // (literal) leaf-count constants.
    template<typename Parent, std::size_t I, typename Seq> struct element_leaf_prefix_impl;
    template<typename Parent, std::size_t I, std::size_t... J>
    struct element_leaf_prefix_impl<Parent, I, std::index_sequence<J...>>
    {
      using type = kumi::tuple<
          std::integral_constant<std::size_t, leaf_count_v<element_value_t<Parent, J>>>...>;
      static constexpr std::size_t value =
          kumi::fold_left([](std::size_t acc, auto const& c) { return acc + c.value; },
                          type {},
                          std::size_t {0});
    };

    template<typename Parent, std::size_t I>
    inline constexpr std::size_t element_leaf_prefix =
        element_leaf_prefix_impl<Parent, I, std::make_index_sequence<I>>::value;

    // Forward declaration : `build_nested_element` recurses through `build_nested` (mutual).
    template<typename Parent, std::size_t Base, typename RefTuple>
    constexpr auto build_nested(RefTuple const& refs);

    // One element's contribution to the nested proxy : a leaf reference (pulled from the flat
    // leaf-reference tuple `refs`), or a recursively nested structure for an inner product. When
    // `Parent` is a record, the contribution is wrapped in its labeled field so the record-ness
    // (and labels) are preserved.
    template<typename Parent, std::size_t I, std::size_t Base, typename RefTuple>
    constexpr decltype(auto) build_nested_element(RefTuple const& refs)
    {
      using E                   = element_value_t<Parent, I>;
      constexpr std::size_t p   = Base + element_leaf_prefix<Parent, I>;
      constexpr auto        own = field_label<Parent, I>();
      if constexpr(kumi::concepts::product_type<E>)
      {
        auto nested = build_nested<E, p>(refs);
        if constexpr(kumi::concepts::record_type<Parent>)
          // Move the nested group into its field by VALUE : capture_field on a non-const lvalue
          // would bind a *reference* to the local `nested`, which would dangle past this return.
          // Moving copies the (reference-holding) tuple itself — its elements keep aliasing the
          // blob via the heap leaf references.
          return kumi::capture_field<kumi::name<own> {}>(std::move(nested));
        else return nested;
      }
      else
      {
        if constexpr(kumi::concepts::record_type<Parent>)
          return kumi::capture_field<kumi::name<own> {}>(kumi::get<p>(refs));
        else return kumi::get<p>(refs);
      }
    }

    // Rebuild the nested structure (tuple or labeled record) of `Parent` from the flat leaf
    // reference tuple `refs`, starting at leaf index `Base`; consumes exactly
    // `leaf_count_v<Parent>` entries of `refs`.
    template<typename Parent, std::size_t Base, typename RefTuple>
    constexpr auto build_nested(RefTuple const& refs)
    {
      return [ & ]<std::size_t... I>(std::index_sequence<I...>)
      {
        if constexpr(kumi::concepts::record_type<Parent>)
          return kumi::make_record(build_nested_element<Parent, I, Base>(refs)...);
        else
          return kumi::tuple<decltype(build_nested_element<Parent, I, Base>(refs))...> {
              build_nested_element<Parent, I, Base>(refs)...};
      }(std::make_index_sequence<kumi::size_v<Parent>> {});
    }

    // The BUNDLE TYPE of a region of a PRODUCT `E` over `Shape` under the storage order `Order` :
    // the single TYPE computation behind `make_bundle` (its value-level twin, which builds the
    // leaf origins of this very type) — one explicit fiber per flattened leaf (its own origin
    // dimension, `as_dimension_v` over the origin's value form : the absorbed static value, or
    // the wildcard for a stored one). The index-dependent byte step is NOT a bundle type
    // parameter : it is the space's AXES (`__::axes_of<E, Shape, Order>`), which the read
    // receives together with the shape — the bundle holds only its fibers.
    // Product-only : a uniform (scalar) kind's topology is the single bare fiber `as_fiber_t<E>`,
    // never a bundle.
    template<typename E, typename Order, typename Shape, typename Is> struct as_bundle_of;
    template<typename E, typename Order, typename Shape, std::size_t... I>
    struct as_bundle_of<E, Order, Shape, std::index_sequence<I...>>
    {
      static_assert(kumi::concepts::product_type<E>,
                    "as_bundle_t is product-only : a uniform (scalar) kind is the bare fiber "
                    "as_fiber_t<E>, not a bundle");
      using ax_t = __::axes_of<E, Shape, Order>;
      using type = bundle_t<E,
                            kwk::fiber_t<kumi::element_t<I, leaves_t<E>>,
                                         __::as_dimension_v<decltype(leaf_origin<E, I, ax_t, Shape>(
                                             std::size_t {0}))>>...>;
    };
  }
  //==================================================================================================================
  /**
    @ingroup topology
    @brief The sheaf over a shared blob : one fiber per flattened leaf of the kind.

    The bundle IS its fibers : a `kumi::tuple` of per-leaf fibers (its only stored state), each
    fiber carrying its own origin (the leaf's own byte size is `sizeof(leaf)`, a type-level fact
    read by the fiber's `byte_stride()`). A product kind gives one fiber per flattened leaf. A
    bundle is PRODUCT-ONLY : a one-fiber space (a uniform kind, a field view cut from a product
    parent) is the BARE FIBER, never a bundle. The blob base pointer, the space's AXES (the
    index-dependent part of the address) and the shape are supplied by the caller; the
    origin (the per-leaf base) is the fiber's own state. `offset<I>()` is a pull-time helper that
    reads the bundle's fibers, not an additional stored member.

    ## Example:
    @include doc/soa.cpp
  **/
  //==================================================================================================================
  template<typename Kind, typename... Fibers>
  struct bundle_t
      : __::self_property<bundle_t<Kind, Fibers...>, __::topology_id>
      , kumi::tuple<Fibers...>
  {
    static_assert(kumi::concepts::product_type<Kind>,
                  "bundle_t is product-only : a uniform (scalar) kind is the bare fiber "
                  "as_fiber_t<Kind>, never a one-fiber bundle");

    // The read `operator()` below (bundle, base, index, axes) would otherwise HIDE the
    // inherited identity `operator()(topology_id)` of the "field over itself" protocol, breaking
    // the option bag's `kumi::concepts::field` requirement (a sub-view carries the parent's
    // bundle as its `__::topology` value). Re-expose it : the two overloads differ in arity, so
    // resolution stays unambiguous.
    using __::self_property<bundle_t<Kind, Fibers...>, __::topology_id>::operator();

    using kind_type   = Kind;

    //================================================================================================================
    /**
      @brief The (compile-time) sheaf of per-leaf fibers held by this bundle.

      The bundle IS this tuple (its only stored state); each fiber carries its own origin.
    **/
    //================================================================================================================
    using fibers_type = kumi::tuple<Fibers...>;

    // The bundle is a trivial value : default the copy/move. The origins constructor below takes
    // one origin VALUE FORM per fiber (a `constant` for an absorbed origin, a runtime
    // `std::size_t` for a stored one, a wildcard for an absorbed slot the caller does not spell) —
    // each origin is validated by the fiber's own ctor, the single normalization point, at the
    // fiber construction. That, together with these explicit copy/move
    // declarations, keeps a copy of the bundle from ever being routed through the origins
    // constructor. The default ctor covers the fully-absorbed case (every origin static).
    constexpr bundle_t() noexcept
        : fibers_type()
    {
    }
    constexpr bundle_t(bundle_t const&) noexcept = default;
    constexpr bundle_t(bundle_t&&) noexcept      = default;

    //================================================================================================================
    /**
      @brief Initializes the per-leaf fibers from their origin value forms.

      A fiber whose offset is absorbed (static) validates and drops the value, a stored (dynamic)
      one keeps it — the SAME construction for both, the fiber's own ctor is the normalization
      point.

      @tparam Offs the origin value form types, one per fiber.
      @param offs the per-leaf origin value forms.
    **/
    //================================================================================================================
    template<typename... Offs>
      requires(sizeof...(Offs) == sizeof...(Fibers))
    constexpr bundle_t(Offs&&... offs) noexcept(
        std::is_nothrow_constructible_v<fibers_type, Fibers...>)
        : fibers_type(__::build_bundle<fibers_type>(KWK_FWD(offs)...))
    {
    }

    //================================================================================================================
    /**
      @brief Exposes the bundle as its own topology

      The shared read interface the collection calls uniformly, whether the topology is a bundle
      or a bare fiber. The cast runs here (a member of bundle) so it can reach the bundle through
      the enclosing collection's *private* bases.

      @tparam Self the bundle's own type (value, lvalue or rvalue reference).
      @param self the bundle to expose.
      @return the bundle itself, forwarded with the value category of `self`.
    **/
    //================================================================================================================
    template<typename Self>
    [[nodiscard]] KWK_ABI constexpr decltype(auto) topology(this Self&& self) noexcept
    {
      using self_t = __::copy_cvref_t<Self, bundle_t>;
      return std::forward_like<Self>(static_cast<self_t&>(self));
    }

    //================================================================================================================
    /**
      @brief The byte offset of field `I`, pulled from its fiber

      @tparam I the index of the flattened leaf.
      @return the leaf's origin offset, in bytes, from the blob base.
    **/
    //================================================================================================================
    template<std::size_t I> constexpr std::size_t offset() const noexcept
    {
      return kumi::get<I>(static_cast<fibers_type const&>(*this)).offset();
    }

    //================================================================================================================
    /**
      @brief The fiber pointer(s) given the blob base

      A tuple of one byte-pointer per field (`base + o_I`).

      @tparam Self the self type.
      @tparam Base the base pointer type.
      @param base the blob base pointer.
      @return a tuple of per-leaf byte pointers.
    **/
    //================================================================================================================
    template<typename Self, typename Base> constexpr auto data(this Self&& self, Base* base)
    {
      using self_t = std::
          conditional_t<std::is_const_v<std::remove_reference_t<Self>>, bundle_t const, bundle_t>;
      // Byte-domain walk : each fiber's origin is a byte count, so the offset stays in the native
      // pointer-arithmetic type `ptrdiff_t` (a `size_type` element count would mis-scale it).
      return kumi::map([ & ](auto f) { return base + static_cast<std::ptrdiff_t>(f.offset()); },
                       static_cast<fibers_type const&>(static_cast<self_t const&>(self)));
    }

    //================================================================================================================
    /**
      @brief The flat depth-first tuple of *leaf references* of the `index`-th point

      The per-leaf address is resolved by the bundle's single `get<I>` formula, each reference
      kept (references are preserved explicitly — a `kumi::map` / `kumi::make_tuple` would decay
      them to values, which would silently copy instead of alias). The BLOB-SIDE twin of
      `__::leaf_refs_of` (the same walk over a value proxy) : the leaf-leaf pairing of the
      population paths (`kwk::fill`) runs over this tuple.

      @tparam Self the self type.
      @tparam Base the base pointer type.
      @tparam Axes the axes type carrying the byte readout.
      @tparam Shp the shape of the space.
      @param base the blob base pointer.
      @param index the flat element index to address.
      @param ax the space's axes.
      @param shp the shape of the space.
      @return the flat tuple of per-leaf references at `index`.
    **/
    //================================================================================================================
    template<typename Self, typename Base, typename Axes, concepts::shape Shp>
    [[nodiscard]] constexpr auto leaf_refs(this Self&                 self,
                                           Base*                      base,
                                           kwk::config::position_type index,
                                           Axes const&                ax,
                                           Shp const&                 shp)
    {
      return [ & ]<std::size_t... I>(std::index_sequence<I...>)
      {
        return kumi::tuple<decltype(self.template get<I>(base, index, ax, shp))...> {
            self.template get<I>(base, index, ax, shp)...};
      }(std::make_index_sequence<std::tuple_size_v<fibers_type>> {});
    }

    //================================================================================================================
    /**
      @brief The `index`-th point of the space over the blob base

      A tuple of per-field typed references (one per fiber). The space's AXES are THREADED from
      the enclosing collection : the per-leaf byte step is the axes' own
      `step<Shape>(index, elsize)`, with the leaf's own size threaded in, so the read takes no
      order argument. The `index` IS the stride's readout — the inner product of the
      resolved position with the collection's element stride — so this reading is correct for
      whatever (row-major, column-major, or custom) element stride the collection carries, and
      for whatever sink produced the index. The nested (inner-grouped) case decomposes that
      index against the inner block : whole inner blocks pace by the block pitch and the
      in-block offset by the leaf's size, while a flat one degenerates to the plain
      `index · s_J` reading. The
      address is laundered inline at the fiber (the resolve step) : `base` plus the byte offset,
      reinterpreted to the scalar type and `std::launder`-ed. Constness is carried by `Base` —
      a `std::byte const*` yields `Kind const*`, a `std::byte*` yields `Kind*`, so no
      const_cast is ever needed.

      @tparam Self the self type.
      @tparam Base the base pointer type.
      @tparam Axes the axes type carrying the byte readout.
      @tparam Shp the shape of the space.
      @param base the blob base pointer.
      @param index the flat element index to address.
      @param ax the space's axes.
      @param shp the shape of the space.
      @return the structured (nested) value of the point, mirroring the kind's own nesting.
    **/
    //================================================================================================================
    template<typename Self, typename Base, typename Axes, concepts::shape Shp>
    constexpr decltype(auto) operator()(this Self&                 self,
                                        Base*                      base,
                                        kwk::config::position_type index,
                                        Axes const&                ax,
                                        Shp const&                 shp)
    {
      // Product mode: leaf `I` sits at `data(base)[I]`, a byte pointer already offset to that
      // leaf's region; advance within the fiber by the axes' per-leaf byte step. The
      // flat depth-first tuple of *leaf references* (`leaf_refs`) is then re-nested to mirror
      // the kind's own structure (record of references for a record kind, tuple otherwise).
      // The re-nesting is the one walk a kumi algorithm cannot do : `build_nested` must rebuild
      // the KIND's own nesting from the flat leaves, which is a recursion over the kind, not a
      // traversal of the leaf tuple.
      return kwk::__::build_nested<Kind, 0>(self.leaf_refs(base, index, ax, shp));
    }

    //================================================================================================================
    /**
      @brief Per-leaf addressing : the `J`-th flattened leaf at flat element `index`

      A reference (mutable or const, carried by `Base`) to the `J`-th flattened leaf of the
      product kind, over `base`, addressed by the space's axes. This is THE single address
      formula for product addressing — flat SoA, interleaved AoS, blocked AoSoA, and nested
      (at any depth) all collapse into the axes' one `step<Shape>(index, elsize)` — so the
      enclosing collection and the population paths resolve a leaf without ever branching on the
      layout. The fiber owns the leaf's origin (flat SoA block offset / AoS record offset /
      aligned intra-block SoA origin); the axes own the index-dependent part, and the
      leaf's own byte size (`sizeof(leaf)`) is threaded in.

      @tparam J the index of the flattened leaf.
      @tparam Self the self type.
      @tparam Base the base pointer type.
      @tparam Axes the axes type carrying the byte readout.
      @tparam Shp the shape of the space.
      @param base the blob base pointer.
      @param index the flat element index to address.
      @param ax the space's axes.
      @return a reference to the leaf's element at `index`.
    **/
    //================================================================================================================
    template<std::size_t J, typename Self, typename Base, typename Axes, concepts::shape Shp>
    constexpr decltype(auto) get(this Self&                 self,
                                 Base*                      base,
                                 kwk::config::position_type index,
                                 Axes const&                ax,
                                 Shp const&) noexcept
    {
      return kumi::get<J>(static_cast<fibers_type const&>(self))
          .resolve(base, ax.template leaf_step<J, Shp>(index));
    }

    template<typename CharT, typename Traits>
    friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                         bundle_t const&) noexcept
    {
      return os << "Bundle";
    }
  };

  //==================================================================================================================
  /**
    @ingroup topology
    @brief The public bundle type (natural name of the property) : the sheaf of its explicit
           fibers.

    @tparam Kind the product kind the bundle paces.
    @tparam Fibers the per-leaf fiber types, one per flattened leaf of the kind.
  **/
  //==================================================================================================================
  template<typename Kind, typename... Fibers> using bundle = bundle_t<Kind, Fibers...>;

  // Field topology access : the free `get<I>(topology)` (found by ADL) hands back the
  // `I`-th self-describing fiber of a product bundle. A field view is a one-fiber space (a BARE
  // FIBER at origin 0, never a bundle) that KEEPS the parent's axes whole and whose fiber paces
  // the field's leaf `I` (the leaf index the fiber carries, so the read routes through the
  // axes' per-leaf readout at that leaf — the nested one when the parent's record is itself
  // nested) : the enclosing collection's `kwk::get<I>` factory (in `container/builder.hpp`)
  // assembles it.
  //==================================================================================================================
  /**
    @ingroup topology
    @brief Free `get<I>(topology)` : the `I`-th self-describing fiber of a product bundle.

    Found by ADL. The canonical topology-level fiber access — `get<I>(self->topology())`, never
    `bundle::get<I>`, never a `.template` spelling.

    @tparam I the index of the flattened leaf.
    @tparam Kind the product kind the bundle paces.
    @tparam Fibs the per-leaf fiber types.
    @param b the bundle.
    @return the `I`-th self-describing fiber of `b`.
  **/
  //==================================================================================================================
  template<std::size_t I, typename Kind, typename... Fibs>
  constexpr decltype(auto) get(bundle_t<Kind, Fibs...> const& b) noexcept
  {
    return kumi::get<I>(static_cast<typename bundle_t<Kind, Fibs...>::fibers_type const&>(b));
  }

  template<std::size_t I, typename Kind, typename... Fibs>
  constexpr decltype(auto) get(bundle_t<Kind, Fibs...>& b) noexcept
  {
    return kumi::get<I>(static_cast<typename bundle_t<Kind, Fibs...>::fibers_type&>(b));
  }

  //==================================================================================================================
  /**
    @ingroup topology
    @brief The bundle TYPE of a region of a PRODUCT `E` over `Shape` under the storage order
           `Order`

    The single TYPE computation behind `make_bundle` (which builds the value of this very type)
    : one explicit fiber per flattened leaf, each at its `leaf_origin` (the space's axes
    select the rule). Product-only — a uniform (scalar) kind is the bare fiber
    `as_fiber_t<E>`. The region's byte size is the space's `Axes::region_bytes<Shape>(count)`
    sizing fact (the axes derived from the (kind, shape, order) triple).

    @tparam E the product kind.
    @tparam Order the storage order option type.
    @tparam Shape the shape of the region.
  **/
  //==================================================================================================================
  template<typename E, typename Order, concepts::shape Shape>
  using as_bundle_t = typename __::
      as_bundle_of<E, Order, Shape, std::make_index_sequence<__::leaf_count_v<E>>>::type;

  //==================================================================================================================
  /**
    @ingroup topology
    @brief Build the topology for a region of `count` elements of a PRODUCT kind

    A product kind yields a `bundle` — one fiber per flattened leaf, each placed at its
    `leaf_origin` (the space's axes select the rule) — the VALUE of
    `as_bundle_t<E, Order, Shape>` : the storage order `Order` is a CONSTRUCTION-TIME VALUE
    consumed into the fibers' per-leaf origin dimensions — the read takes no order argument,
    the index-dependent byte step being the space's own axes. Product-only : a uniform
    (scalar) space is the bare fiber `as_fiber_t<E>` (origin 0, empty and EBO-able, so a scalar
    collection adds no bytes). The region's byte size is NOT returned with the topology : it is
    the space's `Axes::region_bytes<Shape>(count)` sizing fact.

    @tparam E the product kind.
    @tparam Order the storage order option type.
    @tparam Shape the shape of the region.
    @param count the number of elements in the region.
    @return the `bundle` topology of the region.
  **/
  //==================================================================================================================
  template<typename E, typename Order, concepts::shape Shape>
  constexpr auto make_bundle(kwk::config::position_type count) -> as_bundle_t<E, Order, Shape>
  {
    static_assert(kumi::concepts::product_type<E>,
                  "make_bundle is product-only : a uniform (scalar) space is the bare fiber "
                  "as_fiber_t<E>");
    using ax_t = __::axes_of<E, Shape, Order>;
    // The per-leaf origin VALUE FORMS (a `constant` for an absorbed origin, a runtime
    // `std::size_t` for a stored one) straight into the bundle's own origins ctor : ONE uniform
    // construction — each fiber's own ctor normalizes its form on its own offset slot.
    return [ & ]<std::size_t... I>(std::index_sequence<I...>)
    {
      return as_bundle_t<E, Order, Shape> {kwk::__::leaf_origin<E, I, ax_t, Shape>(count)...};
    }(std::make_index_sequence<__::leaf_count_v<E>> {});
  }
}

//======================================================================================================================
/* Tuple protocol : a bundle is a product of its per-field fibers — one `fiber` per flattened leaf
   of the kind. `kumi::get<I>(bundle)` hands back the `I`-th fiber (offset); callers pull
   `.offset()` off it. The tuple rank is the number of fibers (one per flattened leaf). */
//======================================================================================================================
namespace std
{
  template<std::size_t I, typename Kind, typename... Fibs>
    requires(I < sizeof...(Fibs))
  struct tuple_element<I, kwk::bundle_t<Kind, Fibs...>>
  {
    using type = kumi::element_t<I, kumi::tuple<Fibs...>>;
  };

  template<typename Kind, typename... Fibs>
  struct tuple_size<kwk::bundle_t<Kind, Fibs...>>
      : std::integral_constant<std::size_t, sizeof...(Fibs)>
  {
  };
}

//======================================================================================================================
// Bundle record protocol: a bundle whose `Kind` is a labeled kumi *record* is itself a record (its
// fibers take the field labels via `kumi::label_of`); a plain-tuple kind yields a tuple bundle. The
// record-ness is asserted through the inline variable `kumi::is_record_type_v` — never a struct
// specialization with `std::true_type`.
//======================================================================================================================
namespace kumi
{
  template<typename Kind, typename... Fibs>
    requires(kumi::concepts::record_type<Kind> && sizeof...(Fibs) == kumi::size_v<Kind>)
  inline constexpr bool is_record_type_v<kwk::bundle_t<Kind, Fibs...>> = true;
}
