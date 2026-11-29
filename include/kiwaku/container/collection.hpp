//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/detail/product_type.hpp>
#include <kiwaku/fwd.hpp>
#include <kiwaku/memory/blob.hpp>
#include <kiwaku/utility/layout.hpp>
#include <kiwaku/utility/layout/axes.hpp>
#include <kiwaku/utility/accessor.hpp>
#include <kiwaku/utility/topology.hpp>
#include <kiwaku/settings/kind.hpp>
#include <kiwaku/settings/options.hpp>
#include <kiwaku/settings/source.hpp>
#include <kiwaku/settings/layout.hpp>
#include <kiwaku/settings/callable.hpp>
#include <kiwaku/settings/accessor.hpp>
#include <kiwaku/container/traits.hpp>
#include <kiwaku/concepts/collection.hpp>
#include <kiwaku/concepts/fully.hpp>
#include <kiwaku/concepts/value.hpp>
#include <utility>

namespace kwk
{
  namespace __
  {
    // The collection's empty slot states. The component pack has a fixed shape — (storage,
    // layout, bundle, axes, accessor, finder, callable, kind) — and the builder packs one of
    // these markers for a slot the space does not carry. A marker carries no member of the slot
    // it stands in for (`no_storage` no `data()`, `no_finder` no `resolve()`, `no_callable` no
    // `generator()`) : a member lookup through a packed marker fails exactly as it did when the
    // component was absent from the pack, while the read path branches on the slot's empty state
    // (the collection's `has_finder` / `has_generator` facts) instead of probing member presence.
    struct no_storage
    {
    };
    struct no_finder
    {
    };
    struct no_callable
    {
    };
  }

  //====================================================================================================================
  /**
    @class collection
    @ingroup container
    @brief The concrete collection type every `kwk::table` / `kwk::view` factory builds.

    A collection is the fixed slot pack (storage, layout, bundle, axes, accessor, finder,
    callable, kind) produced by `kwk::builder` : one slot per component, the empty state
    (`kwk::__::no_storage` / `no_finder` / `no_callable`) where the space carries none. It is not
    normally named directly : the factories deduce the concrete `collection<Opts...>`
    specialization, and `kwk::table_t<Opts...>` / `kwk::view_t<Source, Opts...>` compute it.

    The components are exposed through the `operator->` properties interface : `shape()`,
    `stride()`, `layout()`, `kind()`, `topology()`, `accessor()`, `storage()`, `axes()`, plus the
    derived `size()` (element count), `cosize()` (flat extent) and `indexes(dim)` (the valid
    positions of one dimension). `ndim` and `itemsize` are static members of the collection
    itself. The axes are a property of the space — the type-level tuple of the space's individual
    axes, derived from the (kind, shape, storage order) at construction for a built table or a
    sub-view, kept from the parent for a field view — and are ALSO the ground truth of the byte
    space : the
    record size `R` and the shape-dependent byte facts (the block length, the block pitch, the
    per-index step, the region span) are consteval members of the axes, read at the read site with
    the shape the axes live alongside.
    Positions are read and written through the `operator[]` overloads (see below), and a product
    (SoA) kind's fields are reached through `kwk::get<I>`.

    @tparam Opts the (decayed) component types of the assembled pack.

    ## Example:
    @include doc/container.cpp
  **/
  //====================================================================================================================
  template<typename... Opts> struct collection
  {
  private:
    struct KWK_STRUCT_ABI properties_t : Opts...
    {
      //==================================================================================================================
      /**
        @brief Total number of elements of the collection

        The product of the shape's extents. Both the layout and the bundle expose a `size()`;
        this one reports the layout's element count so `collection->size()` is unambiguous.

        ## Example:
        @include doc/container.cpp
      **/
      //==================================================================================================================
      [[nodiscard]] KWK_ABI constexpr auto size() const noexcept { return this->layout().size(); }

      //==================================================================================================================
      /**
        @brief Cosize of the layout : the extent of the underlying flat storage

        The number of elements the layout's embedding spans, i.e. the size of the region the
        collection reads from (>= `size()` for non-compact layouts).

        ## Example:
        @include doc/layout.cpp
      **/
      //==================================================================================================================
      [[nodiscard]] KWK_ABI constexpr auto cosize() const noexcept
      {
        return this->layout().cosize();
      }

      //==================================================================================================================
      /**
        @brief The set of valid positions of one dimension

        Runs the accessor's index generator for dimension `dim` against the shape — the
        positions a `kwk::slicer` may take along that axis. Nesting the ranges of each
        dimension scans the whole collection; the nesting picks the visit order, the storage
        order defines where each position lives in memory.

        @tparam Dim the (integral) dimension descriptor.
        @param dim the dimension.

        ## Example:
        @include doc/indexes.cpp
      **/
      //==================================================================================================================
      template<typename Dim> [[nodiscard]] constexpr decltype(auto) indexes(Dim dim) const noexcept
      {
        return this->accessor().indexes(dim, this->shape());
      }
    } properties;

    // The types the collection reads with, read off the stored bag : the accessor the collection
    // carries, and the (axes, shape, stride) triple the builder's re-base checks against — the
    // type-level inputs of the blocked-rebase gate and the canonical-stride backstop.
    using accessor_t = std::remove_cvref_t<decltype(properties.accessor())>;
    using axes_t     = std::remove_cvref_t<decltype(properties.axes())>;
    using shape_t    = std::remove_cvref_t<decltype(properties.shape())>;
    using stride_t   = std::remove_cvref_t<decltype(properties.stride())>;

  public:
    // The slot's empty state : the builder packs the `__::no_*` marker for a slot the space does
    // not carry, and the read path branches on the marker, not on member presence. Each marker
    // names exactly one slot (only the finder slot can be `__::no_finder`, only the value-sink
    // slot `__::no_callable`), so pack containment IS the slot test. These are the collection's
    // own slot facts, exposed so the builder's collection route reads them directly (a
    // member-presence probe would re-derive what the pack already states).
    static constexpr bool has_finder    = !(std::is_same_v<Opts, __::no_finder> || ...);
    static constexpr bool has_generator = !(std::is_same_v<Opts, __::no_callable> || ...);

  private:
    // Nothrow of the function-backed value terminal : the read path copies the packed generator
    // callable out of the option and invokes it, so a throwing callable — or one that is not
    // nothrow-copyable — drops the path's guarantee. A memory-backed space carries no generator
    // (its value-sink slot holds the empty state) and stays vacuously nothrow : the condition is
    // type-dependent on the slot, so the other branch never instantiates. The copy is read
    // through the standard trait rather than the `generator()` call (a by-value return gives a
    // conservatively false implicit specification on both toolchains) ; the call, through the
    // callable's own specification.
    static constexpr bool generator_nothrow() noexcept
    {
      if constexpr(has_generator)
      {
        using C = std::remove_cvref_t<decltype(std::declval<collection&>()->generator())>;
        // The probe argues the exact index the read hands the terminal (a `position_type`), so a
        // type-sensitive callable reports the throwability of the call the path actually makes.
        return std::is_nothrow_copy_constructible_v<C> &&
               noexcept(std::declval<C&&>()(kwk::config::position_type {0}));
      }
      else return true;
    }

    // Nothrow of the key-addressed terminal : the read path resolves the key through the carried
    // finder for an associative space, so a throwing finder strategy drops the path's guarantee.
    // An indexable space (its finder slot holds the empty state) stays vacuously nothrow (the
    // built-in lookup resolves noexcept).
    static constexpr bool finder_nothrow() noexcept
    {
      if constexpr(has_finder)
      {
        using F = std::remove_cvref_t<decltype(std::declval<collection&>()->finder())>;
        return noexcept(std::declval<F&>().resolve(std::declval<typename F::key_type>()));
      }
      else return true;
    }

    // Nothrow of the re-base routes (the slicer / partial-index `operator[]`) : both rebuild the
    // sub-view through the builder with the collection as a collection source, and the re-base is
    // nothrow when neither of its type-settleable throw sources can fire :
    //  - the blocked-rebase gate, which throws KWK_ERROR when the collection's own reading is
    //    blocked (the record axis spliced penultimate over a static last extent) over its own
    //    shape and not NESTED-blocked (a nested-blocked reading paces its leaves through a
    //    block-length hierarchy the single-`W` gate cannot express, so its re-base is left to its
    //    own composition);
    //  - the canonical-stride backstop, which only exists for a dynamic (shape, stride) — a
    //    fully static geometry compiles it out.
    // The re-base's remaining checks (the offset bound, the region fit) are value-dependent and
    // fire only on out-of-range input — a slicer does not clamp one — so the guarantee on the
    // re-base routes covers in-range slicing.
    static constexpr bool rebase_nothrow() noexcept
    {
      return (!axes_t::template blocked<shape_t>() || axes_t::template nested_blocked<shape_t>()) &&
             (concepts::fully_static<shape_t> && concepts::fully_static<stride_t>);
    }

    // The read/write/resolve path is nothrow unless the carried sink is parametric (a
    // shape-reading sink reports a shape its curve does not cover with KWK_ERROR) or a carried
    // terminal throws (the generator on a function-backed space, the finder on an associative
    // one). The slice / partial-index routes additionally re-run the builder as a re-base, and
    // are nothrow only while `rebase_nothrow()` settles its throw sources (see above) : the
    // built-in stages throw through nothing else on in-range input.
    static constexpr bool path_nothrow =
        !accessor_t::parametric_sink && generator_nothrow() && finder_nothrow() && rebase_nothrow();

  public:
    using impl_type                     = properties_t;

    using size_type                     = typename impl_type::size_type;
    using value_type                    = typename impl_type::kind_t;
    using source_type                   = void;

    //==================================================================================================================
    /**
      @brief Number of dimensions of the collection's shape

      The compile-time dimension count of the (possibly nested) shape.
    **/
    //==================================================================================================================
    static constexpr size_type ndim     = impl_type::ndim;

    //==================================================================================================================
    /**
      @brief Size in bytes of one element of the collection

      The element width the storage is laid out in : the kind's element size for a uniform
      collection, the record size for a product (SoA) one.
    **/
    //==================================================================================================================
    static constexpr size_type itemsize = impl_type::itemsize;

    template<typename... Args>
      requires(sizeof...(Args) == sizeof...(Opts))
    constexpr collection(Args&&... args)
        : properties(KWK_FWD(args)...)
    {
    }

    //==================================================================================================================
    /**
      @brief Member access to the collection's properties

      Returns a pointer to the properties base so that `collection->shape()`,
      `collection->size()`, `collection->kind()`, ... all resolve on the stored components.

      @return a pointer to the stored properties object.
    **/
    //==================================================================================================================
    constexpr impl_type*       operator->() noexcept { return &properties; }
    constexpr impl_type const* operator->() const noexcept { return &properties; }

    //==================================================================================================================
    /**
      @brief Reads the value at a position given as a kumi tuple of indices

      Spreads a `kumi::tuple` (or any `kwk::concepts::position`) of indices over the scalar
      `operator[]`. Slicers are excluded on purpose : they route to the slicing overload.

      @tparam T the position (product of indices) type.
      @param t the position.
      @return a reference to the element at `t`.

      ## Example:
      @include doc/matrix.cpp
    **/
    //==================================================================================================================
    template<kwk::concepts::position T>
      requires(!kwk::concepts::slicer<std::remove_cvref_t<T>>)
    constexpr decltype(auto) operator[](T&& t) noexcept(path_nothrow)
    {
      return kumi::apply([ & ](auto&&... i) -> decltype(auto) { return (*this)[ KWK_FWD(i)... ]; },
                         KWK_FWD(t));
    }

    //==================================================================================================================
    /**
      @brief Reads (or slices) the value at a scalar position

      The view resolves the indices into a flat offset, then reads the storage — or hands the
      offset to the space's generator terminal when the collection is function-backed. An
      associative space resolves the key through its finder first; an indexable space runs the
      position through the view's transform and traversal. Indices are handled per leaf : a real
      (fractional) leaf is snapped back onto the lattice by the chain's continuous quantizer front
      gate when present, and truncated onto it otherwise (the finite space) — a pack may mix
      integral and real indices. Fewer indices than `ndim` yield an inner sub-view instead of a
      scalar, which always truncates toward zero : a sub-view re-runs the traversal over the
      sub-shape, which a parametric (shape-reading) sink cannot soundly do, so a partial index
      over a parametric collection is refused at the type level (a full index — a scalar read —
      is unaffected).

      @tparam Self the collection's own type.
      @tparam Is the index types.
      @param is the indices.
      @return a reference to the element at the position, or an inner sub-view when fewer than
              `ndim` indices are given.

      ## Example:
      @include doc/matrix.cpp
    **/
    //==================================================================================================================
    template<typename Self, kwk::concepts::arithmetic_value... Is>
    // A parametric (shape-reading) traversal cannot be re-based onto a sub-shape : the curve
    // over the sub-shape is not the parent's curve restricted to the slice, so a partial index
    // (a sub-view) over a parametric collection is refused at the type level. A full index — a
    // scalar read — is unaffected.
      requires(sizeof...(Is) >= 1 && !(accessor_t::parametric_sink && sizeof...(Is) < ndim))
    constexpr decltype(auto) operator[](this Self&& self, Is... is) noexcept(path_nothrow)
    {
      if constexpr(sizeof...(Is) < ndim) return self.inner_view(is...);
      else return self.resolve((kumi::tuple {is...}));
    }

    //==================================================================================================================
    /**
      @brief Writes a value at a scalar integral position

      Enabled only when the storage has addressable data AND the accessor is writable — a
      generator-backed accessor produces values on demand, so there is nothing to write to.

      @tparam Self the collection's own type.
      @tparam Is the (integral) index types.
      @tparam Value the value type written.
      @param is the indices.
      @param value the value to write.
    **/
    //==================================================================================================================
    template<typename Self, std::integral... Is, typename Value>
      requires(sizeof...(Is) >= 1 && concepts::writable_storage<Self> &&
               !std::is_same_v<std::remove_cvref_t<Value>, Self> &&
               !std::is_same_v<std::remove_cvref_t<Value>, std::remove_cvref_t<Self>>)
    constexpr void operator[](this Self&& self, Is... is, Value const& value) noexcept(path_nothrow)
    {
      self.set((kumi::tuple {is...}), value);
    }

    //==================================================================================================================
    /**
      @brief Slices the collection with one or more slicers

      A range (slicer) yields a sub-collection re-pointed to the sliced offset : the same
      kind/accessor/storage intent, a reduced shape/stride and a byte shift into the storage.
      A parametric (shape-reading) traversal cannot be soundly restricted to a slice — the curve
      over the sub-region is not the parent's curve restricted to the slice — so slicing a
      parametric collection is refused at the type level.

      @tparam Self the collection's own type.
      @tparam S the slicer types, one per selected dimension.
      @param s the slicers.
      @return the sub-collection re-pointed to the sliced region.

      ## Example:
      @include doc/slicer.cpp
    **/
    //==================================================================================================================
    template<typename Self, kwk::concepts::slicer... S>
    // A slicer always yields a sub-view (a re-base), and a parametric (shape-reading)
    // traversal cannot be re-based : the curve over the sub-region is not the parent's curve
    // restricted to the slice, so the slice is refused at the type level.
      requires(!accessor_t::parametric_sink)
    constexpr auto operator[](this Self&& self, S&&... s) noexcept(path_nothrow)
    {
      auto const [ position, subl ] = self->layout()[ KWK_FWD(s)... ];
      // The sliced start coordinates widen to the flat element domain BEFORE the kumi fold : the
      // per-term `start * stride` products must not run in the (32-bit) size domain or a large
      // stride overflows. The seed is a `position_type`, so the sum accumulates as a flat element
      // offset.
      auto offset_elements          = kwk::__::positioned_dot(position, self->stride());
      // The sub-view is rebuilt from an option bag : the parent rides the bag as a COLLECTION
      // SOURCE (`kwk::source = self`) — the builder re-derives the parent's components (kind,
      // the recovered storage order, the whole accessor pipeline) and re-points the value source
      // at the sliced region — a product re-bases its per-leaf origins in the carried bundle, a
      // uniform space re-points its data, a function-backed space re-bases its callable (the
      // `offset_callable`). The shape / stride are explicit, the `offset` anchors the flat
      // element domain. (A parametric traversal cannot be re-based — this overload is
      // constrained to non-parametric collections.)
      return kwk::builder(kwk::options {kwk::source    = KWK_FWD(self),
                                        kwk::of_shape  = subl.shape(),
                                        kwk::of_stride = subl.stride(),
                                        kwk::offset    = offset_elements});
    }

  private:
    // Write helper : resolve the position to a flat offset (through the view's transform +
    // traversal, or through the finder for an associative space), then assign into the storage
    // through the topology. Only reachable for writable storage (the write `operator[]` is gated
    // by `concepts::writable_storage`).
    template<typename Self, typename Position, typename Value>
      requires(concepts::writable_storage<Self>)
    constexpr void set(this Self&& self, Position&& p, Value const& value) noexcept(path_nothrow)
    {
      // Writable storage means `self->storage().data()` is a `std::byte*` and the topology
      // resolves to typed references. Assigning into the resolved value writes through : a
      // uniform kind gives a plain `value_type&`; a product kind gives the record-of-references
      // proxy, whose `operator=` forwards into every per-leaf fiber. The index-dependent byte
      // step is the space's own axes — derived from the (kind, shape, order), kept from the
      // parent only by a field view — read with the space's own shape. No const_cast is ever
      // needed here.
      self->topology()(
          self->storage().data(), self.resolve_index(KWK_FWD(p)), self->axes(), self->shape()) =
          value;
    }

    // Resolve a position to a flat element offset : through the view's transform + traversal for an
    // indexable space, through the finder (which maps a key to a storage index) for an associative
    // one. Both paths return a non-negative offset the topology / generator consume.
    template<typename Self, typename Position>
    constexpr kwk::config::position_type resolve_index(this Self&& self,
                                                       Position&&  p) noexcept(path_nothrow)
    {
      // The space's addressing mode is the finder slot's empty state : the slot holds a finder
      // for an associative space, the empty marker for an indexable one.
      if constexpr(has_finder)
        return self->finder().resolve(kumi::get<0>(kumi::flatten_all(KWK_FWD(p))));
      else return self->accessor().resolve(KWK_FWD(p), self->shape(), self->stride());
    }

    // The read is wired once, uniformly : the position is resolved to a flat offset (through the
    // view's transform + traversal, or through the finder for an associative space), then the
    // offset selects the value — the generator terminal produces it on the fly for a function-
    // backed space, the topology addresses the blob through the space's own axes for a memory
    // one (a bare fiber for a scalar space, a bundle for a product). The path is conditionally
    // nothrow (path_nothrow) : it throws only through a parametric sink (which reports a shape
    // its curve does not cover with KWK_ERROR), a throwing generator terminal, or a throwing
    // finder strategy.
    template<typename Self, typename Position>
    constexpr decltype(auto) resolve(this Self&& self, Position&& p) noexcept(path_nothrow)
    {
      auto const idx = self.resolve_index(KWK_FWD(p));
      // The value-sink slot decides the path : a packed callable is the terminal of a
      // function-backed space, the empty marker the memory-backed read through the blob.
      if constexpr(has_generator) return self->generator()(idx);
      // The read is wired once, uniformly : the topology (a bare fiber for a scalar space, a
      // bundle for a product) addresses the blob through the space's own axes — derived from
      // the (kind, shape, order), kept from the parent only by a field view — read with the
      // space's own shape.
      else return self->topology()(self->storage().data(), idx, self->axes(), self->shape());
    }

    // Partial indexing : fewer indices than flat `ndim` select an inner block — the structure
    // after consuming `K` leaves from the front of the shape/stride, offset by the dot product of
    // the indices with the leading flattened strides.
    template<typename Self, typename... Is> constexpr auto inner_view(this Self&& self, Is... is)
    {
      constexpr auto K  = sizeof...(Is);
      // The consumed coordinates are LOGICAL — the parent's own indexing domain — and the
      // sub-view inherits the parent pipeline verbatim (base property included), so the origin
      // anchor is the PHYSICAL position the consumed block starts at : each consumed coordinate
      // is translated by the parent's base origin before it is dotted with the leading strides.
      // A 0-based parent (the default) translates by nothing. The anchor reads the carrier's
      // leaf directly in the (unsigned) element-count domain so a static origin wider than
      // `index_type` anchors exactly.
      auto const     b0 = [ & ]()
      {
        if constexpr(accessor_t::has_base)
          return static_cast<kwk::config::position_type>(get<0>(self->accessor().base().self()));
        else return kwk::config::position_type {0};
      }();
      // The partial path truncates each REAL leaf toward zero BEFORE the fold : `2.6` lands on
      // row 2 (the continuous front gate does not run on a sub-view), unlike the full pack which
      // folds the reals whole and truncates the sum. The cast reads every leaf in the
      // element-count domain so the per-term products still fold through `positioned_dot`'s
      // widened domain, never the 32-bit size domain.
      auto offset_elements = kwk::__::positioned_dot(
          kumi::tuple {static_cast<kwk::config::position_type>(is) - b0...},
          kumi::extract(kumi::flatten_all(self->stride()), kumi::index<0>, kumi::index<K>));

      auto const inner_shp  = kwk::__::inner_shape<K>(self->shape());
      auto const inner_strd = kwk::__::inner_stride<K>(self->stride());
      // The sub-view is rebuilt from an option bag, as in `operator[]` : the parent rides the
      // bag as a collection source, the consumed block anchors the `offset`.
      return kwk::builder(kwk::options {kwk::source    = KWK_FWD(self),
                                        kwk::of_shape  = inner_shp,
                                        kwk::of_stride = inner_strd,
                                        kwk::offset    = offset_elements});
    }
  };

  //====================================================================================================================
  /**
    @brief Deduction guide : decay the component arguments into the option pack

    Maps the component arguments onto the variadic pack, decaying each so an lvalue argument does
    not inject reference types (preferred over the constructor's implicit guide, which would
    keep them).

    @tparam Opts the (forwarded) component argument types.
    @param opts the component arguments.
  **/
  //====================================================================================================================
  template<typename... Opts>
  collection(Opts&&... opts) -> collection<std::unwrap_ref_decay_t<Opts>...>;

  //==================================================================================================================
  /**
    @brief Borrowed scalar view over field I of a product (SoA) collection

    Field I of a product (record) kind, exposed as a scalar collection over field I's own fiber,
    re-pointed to its byte offset in the shared storage. The field view and the record view alias
    the same bytes, so writes through one are visible in the other. A non-const collection yields
    a mutable field view; a const collection (or a const-borrowed source) yields a read-only one.

    The view is built by the single factory (`kwk::builder`) : the parent's order / accessor and
    the field-view fiber (the bare fiber at origin 0, carrying the field's leaf index) ride the
    option bag verbatim (defined below).

    @tparam I the field index within the record kind.
    @tparam C the (forwarded) collection type.
    @param collec the collection.
    @return the borrowed scalar collection over field `I`.

    ## Example:
    @include doc/soa.cpp
  **/
  //==================================================================================================================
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

//======================================================================================================================
/* Tuple protocol : collection reflects the kind when it is a product type. */
//======================================================================================================================
namespace std
{
  template<std::size_t I, typename... Opts>
    requires(kumi::concepts::product_type<typename kwk::collection<Opts...>::value_type> &&
             I < kumi::size_v<typename kwk::collection<Opts...>::value_type>)
  struct tuple_element<I, kwk::collection<Opts...>>
      : std::tuple_element<I, typename kwk::collection<Opts...>::value_type>
  {
  };

  template<typename... Opts>
    requires(kumi::concepts::product_type<typename kwk::collection<Opts...>::value_type>)
  struct tuple_size<kwk::collection<Opts...>>
      : std::tuple_size<typename kwk::collection<Opts...>::value_type>
  {
  };
}
