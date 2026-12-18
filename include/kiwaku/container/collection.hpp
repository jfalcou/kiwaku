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
#include <kiwaku/container/cells.hpp>
#include <kiwaku/container/traits.hpp>
#include <kiwaku/concepts/collection.hpp>
#include <kiwaku/concepts/fully.hpp>
#include <kiwaku/concepts/value.hpp>
#include <utility>

namespace kwk
{
  //====================================================================================================================
  /**
    @class collection
    @ingroup container
    @brief The concrete collection type built by `kwk::table` / `kwk::view`.

    A collection is the pack of the components the space carries — the layout, the bundle, the
    axes, the accessor and the kind for every space, the storage for a memory-backed one, the
    finder for an associative one, the callable for a function-backed one — produced by
    `kwk::builder`. A component the space does not carry is simply absent from the pack : a member
    lookup for it fails, and the type-level facts (the addressing mode, the value-sink mode, the
    component types) are read off the pack through the container traits, never stored twice. It is
    not normally named directly : the factories deduce the concrete `collection<Opts...>`
    specialization, and `kwk::table_t<Opts...>` / `kwk::view_t<Source, Opts...>` compute it.

    The components are exposed through the `operator->` properties interface : `shape()`,
    `stride()`, `order()`, `layout()`, `kind()`, `topology()`, `accessor()`, `storage()`,
    `axes()`, `region()` and `placement()` when the collection has them, plus the derived `size()`
  (element count), `cosize()` (flat extent) and `indexes(dim)` (the valid positions of one
  dimension). `ndim` and `itemsize` are static members of the collection itself. Positions are read
  and written through the `operator[]` overloads (see below), and a product (SoA) kind's fields are
  reached through `kwk::get<I>`. The byte facts are in the topology (the record and its
  interleaving), not in the spatial axes.
    @tparam Opts the (decayed) component types of the assembled pack.

    ## Example:
    @include doc/container.cpp
  **/
  //====================================================================================================================
  template<typename... Opts> struct collection
  {
  private:
    struct KIWAKU_STRUCT_ABI properties_t : Opts...
    {
      //==================================================================================================================
      /**
        @brief Total number of elements : the product of the shape's extents (the layout's
        element count, so `collection->size()` is unambiguous).

        ## Example:
        @include doc/container.cpp
      **/
      //==================================================================================================================
      [[nodiscard]] KIWAKU_ABI constexpr auto size() const noexcept
      {
        return this->layout().size();
      }

      //==================================================================================================================
      /**
        @brief Size of the region the collection reads from (>= `size()` for non-compact layouts).

        ## Example:
        @include doc/layout.cpp
      **/
      //==================================================================================================================
      [[nodiscard]] KIWAKU_ABI constexpr auto cosize() const noexcept
      {
        return this->layout().cosize();
      }

      //==================================================================================================================
      /**
        @brief The valid positions of one dimension : the accessor's index generator over that axis.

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

    // Copies the packed generator out of the option and calls it ; the copy is probed through the
    // standard trait (a by-value return gives a conservatively false nothrow specification).
    static constexpr bool generator_nothrow() noexcept
    {
      if constexpr(kwk::__::collection_function_backed_v<collection>)
      {
        using C = std::remove_cvref_t<decltype(std::declval<collection&>()->generator())>;
        // Probe the exact index the read hands the terminal, so a type-sensitive callable
        // reports the throwability of the call the path actually makes.
        return std::is_nothrow_copy_constructible_v<C> &&
               noexcept(std::declval<C&&>()(kwk::config::position_type {0}));
      }
      else return true;
    }

    // Nothrow of the finder's key resolution ; an indexable space (no finder member) is vacuously
    // nothrow.
    static constexpr bool finder_nothrow() noexcept
    {
      if constexpr(kwk::__::collection_associative_v<collection>)
      {
        using F = std::remove_cvref_t<decltype(std::declval<collection&>()->finder())>;
        return noexcept(std::declval<F&>().resolve(std::declval<typename F::key_type>()));
      }
      else return true;
    }

    // Nothrow of the stages before the sink. A finder replaces them on an associative space.
    static constexpr bool stages_nothrow() noexcept
    {
      if constexpr(kwk::__::collection_associative_v<collection>) return true;
      else
        return accessor_t<collection>::template stages_nothrow<std::remove_cvref_t<
            decltype(kwk::as_shape(kumi::flatten_all(std::declval<shape_t<collection>>())))>>;
    }

    // Nothrow unless the carried sink is parametric, a carried stage or terminal (generator,
    // finder) throws, or the geometry is dynamic.
    static constexpr bool path_nothrow =
        !accessor_t<collection>::parametric_sink && stages_nothrow() && generator_nothrow() &&
        finder_nothrow() && concepts::fully_static<shape_t<collection>> &&
        concepts::fully_static<stride_t<collection>>;

    // A slice and a partial index are nothrow when the window guard of a blocked region cannot
    // fire either.
    static constexpr bool rebase_nothrow = path_nothrow && (... && __::linear_v<Opts>);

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
        : properties(KIWAKU_FWD(args)...)
    {
    }

    template<typename Populate, typename... Args>
      requires(sizeof...(Args) == sizeof...(Opts))
    constexpr collection(__::populate_t, Populate&& populate, Args&&... args)
        : properties(KIWAKU_FWD(args)...)
    {
      KIWAKU_FWD(populate)(*this);
    }

  private:
    using lifetime = __::cell_lifetime<value_type, Opts...>;

    template<typename Opt> static constexpr decltype(auto) uninitialized_option(collection const& o)
    {
      if constexpr(__::stack_blob_v<Opt>) return Opt {};
      else if constexpr(__::owning_blob_v<Opt>)
      {
        using order_t = std::remove_cvref_t<decltype(o->order())>;
        return Opt {static_cast<Opt const&>(o.properties).get_allocator(),
                    kwk::region_bytes<value_type, order_t>(o->shape(), o->stride()),
                    __::kind_alignment_v<value_type>};
      }
      else return static_cast<Opt const&>(o.properties);
    }

  public:
    constexpr ~collection()
      requires(!lifetime::destroy)
    = default;

    constexpr ~collection()
      requires(lifetime::destroy)
    {
      __::destroy_cells(*this);
    }

    constexpr collection(collection const&)
      requires(lifetime::default_copy)
    = default;

    constexpr collection(collection const& o)
      requires(!lifetime::default_copy)
        : properties(uninitialized_option<Opts>(o)...)
    {
      __::construct_cells(*this, o);
    }

    constexpr collection(collection&&)
      requires(lifetime::default_move)
    = default;

    constexpr collection(collection&& o)
      requires(!lifetime::default_move)
        : properties(uninitialized_option<Opts>(o)...)
    {
      __::construct_cells(*this, std::move(o));
    }

    constexpr collection& operator=(collection const&)
      requires(lifetime::default_copy)
    = default;

    constexpr collection& operator=(collection const& o)
      requires(!lifetime::default_copy)
    {
      if(this != &o)
      {
        if constexpr(lifetime::stack) __::assign_cells(*this, o);
        else *this = collection(o);
      }
      return *this;
    }

    constexpr collection& operator=(collection&&)
      requires(lifetime::default_move_assign)
    = default;

    constexpr collection& operator=(collection&& o)
      requires(!lifetime::default_move_assign)
    {
      if(this != &o)
      {
        if constexpr(lifetime::stack) __::assign_cells(*this, std::move(o));
        else
        {
          __::destroy_cells(*this);
          properties = std::move(o.properties);
        }
      }
      return *this;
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
      @brief The base bag the builder assembles over this collection when it rides as a
             `kwk::source`

      The slots the bag carries, directly : `kwk::source` (the by-pointer hold of this
      collection), `kwk::kind`, `kwk::of_shape`, `kwk::of_stride`, `kwk::storage_order` (the
      stored order), the whole accessor pipeline ; `kwk::finder` for an associative space ;
      `kwk::callable` for a function-backed one. The user's options merge on top ; the builder's
      gate verifies them against these facts before assembling.
    **/
    //==================================================================================================================
    template<typename Self> [[nodiscard]] KIWAKU_ABI constexpr auto options(this Self&& self)
    {
      // The reference comes off, the constness stays : a const collection holds a `const C`.
      using held_t                   = std::remove_reference_t<Self>;

      constexpr bool function_backed = kwk::__::collection_function_backed_v<collection>;
      constexpr bool associative     = kwk::__::collection_associative_v<collection>;

      // The base fields : the held source (a by-pointer hold, the raw option — the `operator=`
      // spelling would just re-derive the same option through `preprocess_source`) + the layout
      // facts (the stored order among them) + the whole accessor pipeline (the unit of
      // addressing the view / table rides).
      auto const     base_fields =
          kumi::tuple {__::collection_source_option<held_t, !__::borrowable<Self>> {
                           static_cast<held_t*>(std::addressof(self))},
                       kwk::kind          = self->kind(),
                       kwk::of_shape      = self->shape(),
                       kwk::of_stride     = self->stride(),
                       kwk::storage_order = self->order(),
                       __::pipeline       = self->accessor()};
      auto const finder_part = [ & ]()
      {
        if constexpr(associative) return kumi::tuple {kwk::finder = self->finder()};
        else return kumi::tuple<> {};
      }();
      auto const callable_part = [ & ]()
      {
        if constexpr(function_backed) return kumi::tuple {kwk::callable = self->generator()};
        else return kumi::tuple<> {};
      }();
      auto const all = kumi::cat(base_fields, finder_part, callable_part);
      return kumi::apply([](auto&&... f) { return kwk::options {KIWAKU_FWD(f)...}; }, all);
    }

    //==================================================================================================================
    /**
      @brief Read the value at a position given as a tuple of indices

      Spreads a `kumi::tuple` over the scalar `operator[]` ; slicers route to the slicing overload.
      A tuple with fewer indices than the rank on an owning rvalue, such as a temporary table,
      returns an expiring view, whose one use is the source of a table.

      @tparam T the position (product of indices) type.

      ## Example:
      @include doc/matrix.cpp
    **/
    //==================================================================================================================
    template<typename Self, kwk::concepts::position T>
      requires(!kwk::concepts::slicer<std::remove_cvref_t<T>> &&
               (__::integral_position<std::remove_cvref_t<T>> || accessor_t<Self>::continuous ||
                (__::collection_associative_v<collection> &&
                 kumi::size_v<std::remove_cvref_t<T>> >= ndim)))
    constexpr decltype(auto)
    operator[](this Self&& self,
               T&&         t) noexcept(kumi::size_v<std::remove_cvref_t<T>> >= ndim &&
                                       __::is_index_position_v<std::remove_cvref_t<T>>
                                   ? path_nothrow
                                   : rebase_nothrow)
    {
      return kumi::apply([ & ](auto&&... i) -> decltype(auto)
                         { return KIWAKU_FWD(self)[ KIWAKU_FWD(i)... ]; },
                         KIWAKU_FWD(t));
    }

    //==================================================================================================================
    /**
      @brief Read the value at a scalar position

      Resolves the indices into a flat offset — the finder first on an associative space — then
      reads the storage or the generator terminal.

      A floating index compiles with a `kwk::continuous` stage, which gives its integral
      coordinates, or as a key of a `kwk::finder`.

      A call with fewer indices than the rank returns the inner block as a view. On an owning
      rvalue, such as a temporary table, it returns an expiring view, whose one use is the source of
      a table.

      @include doc/matrix.cpp
    **/
    //==================================================================================================================
    template<typename Self, kwk::concepts::arithmetic_value... Is>
      requires(sizeof...(Is) >= 1 && (... && __::is_index_v<Is>) &&
               !(accessor_t<Self>::parametric_sink && sizeof...(Is) < ndim) &&
               ((... && __::integral_position<Is>) || accessor_t<Self>::continuous ||
                (__::collection_associative_v<collection> && sizeof...(Is) >= ndim)))
    constexpr decltype(auto) operator[](this Self&& self, Is... is) noexcept(sizeof...(Is) >= ndim
                                                                                 ? path_nothrow
                                                                                 : rebase_nothrow)
    {
      if constexpr(sizeof...(Is) >= ndim) return self.resolve((kumi::tuple {is...}));
      else if constexpr(__::borrowable<Self>) return self.inner_view(is...);
      else return __::expiring_view {self.inner_view(is...)};
    }

    //==================================================================================================================
    /**
      @brief Slice the collection with one slicer or index per dimension

      A slicer yields a sub-collection re-pointed to the sliced offset, reduced shape and stride. A
      slice of an owning rvalue, such as a temporary table, is an expiring view, whose one use is
      the source of a table.

      The bounds of a slicer count the elements of the dimension from `0`, whatever the base index
      of the collection. An index beside a slicer is an index of the collection, which the base
      index and the boundary apply to, and its dimension has the extent `1` in the slice. It selects
      an element of the collection: the behavior is undefined if it is in the halo of a boundary.

      @tparam S the slicer or index types, one per dimension.

      ## Example:
      @include doc/slicer.cpp
    **/
    //==================================================================================================================
    template<typename Self, typename... S>
      requires((!accessor_t<Self>::parametric_sink ||
                (!kumi::concepts::product_type<value_type> &&
                 !__::collection_associative_v<collection> && __::borrowable<Self>)) &&
               sizeof...(S) == kumi::size_v<shape_t<Self>> && !(... && __::is_index_v<S>) &&
               (... &&
                (kwk::concepts::slicer<S> || (accessor_t<Self>::continuous && __::is_index_v<S>))))
    constexpr auto operator[](this Self&& self, S&&... s) noexcept(
        rebase_nothrow && (... && (__::is_index_v<S> || __::is_nothrow_slicer_v<S>)))
    {
      if constexpr(accessor_t<Self>::parametric_sink) return self.placed_view(s...);
      else
      {
        auto const [ position, subl ] = kumi::apply(
            [ & ](auto const&... slc) { return self->layout()[ slc... ]; }, self.slicers(s...));
        // Start coords widen to the flat domain before the fold : a per-term `start * stride`
        // must not run in the size domain.
        auto offset_elements = kwk::empty_domain(subl.shape())
                                   ? kwk::config::position_type {0}
                                   : kwk::__::positioned_dot(position, self->stride());
        // Rebase : the parent rides as a COLLECTION SOURCE (`kwk::source = self`), the shape /
        // stride explicit, the sliced offset anchoring the flat element domain.
        auto sliced          = kwk::builder(kwk::options {kwk::source    = self,
                                                          kwk::of_shape  = subl.shape(),
                                                          kwk::of_stride = subl.stride(),
                                                          kwk::offset    = offset_elements});
        if constexpr(__::borrowable<Self>) return sliced;
        else return __::expiring_view {std::move(sliced)};
      }
    }

  private:
    //! @brief Builds the slice of a collection read along a curve, a view of the same region with
    //!        the placement of the slice
    template<typename Self, typename... S>
    constexpr auto placed_view(this Self&& self, S const&... s)
    {
      auto const slicers = self.slicers(s...);
      auto const [ position, subl ] =
          kumi::apply([ & ](auto const&... slc) { return self->layout()[ slc... ]; }, slicers);
      auto const steps = kumi::map(
          [](auto const& sl, auto const& dim)
          {
            if constexpr(kumi::concepts::product_type<std::remove_cvref_t<decltype(dim)>>)
              return kumi::map([](auto const&) { return kwk::fixed<1>; }, kumi::flatten_all(dim));
            else return kwk::slice_stride(kwk::fixed<1>, sl);
          },
          __::stepped(self->shape(), slicers),
          self->shape());
      auto const slice = __::make_placement(kumi::flatten_all(position), kumi::flatten_all(steps));
      if constexpr(requires { self->placement(); })
        return kwk::builder(
            kwk::options {kwk::source    = self,
                          kwk::of_shape  = subl.shape(),
                          kwk::of_stride = kwk::to_stride(subl.shape(), self->order()),
                          __::placed     = self->placement().then(slice)});
      else
        return kwk::builder(kwk::options {
            kwk::source    = self,
            kwk::of_shape  = subl.shape(),
            kwk::of_stride = kwk::to_stride(subl.shape(), self->order()),
            __::of_region  = __::region_t {__::compressed_tuple<> {}, self->shape()},
            __::placed     = slice
        });
    }

    //! @brief Converts each subscript to a slicer, an index to the `index_slicer` of the 0-based
    //!        coordinate the stages of the pipeline compute for it
    template<typename Self, typename... S> constexpr auto slicers(this Self&& self, S const&... s)
    {
      if constexpr((... && !__::is_index_v<S>)) return kumi::tuple {kwk::to_slicer(s)...};
      else
      {
        auto const origin = self->accessor().base_origin();
        auto const args   = kumi::forward_as_tuple(s...);
        auto const corner = kumi::map(
            [ origin ](auto const& arg, auto const& dim)
            {
              if constexpr(kumi::concepts::product_type<std::remove_cvref_t<decltype(dim)>>)
                return kumi::map([ origin ](auto const&) { return origin; },
                                 kumi::flatten_all(dim));
              else if constexpr(__::is_index_v<std::remove_cvref_t<decltype(arg)>>) return arg;
              else return origin;
            },
            args,
            self->shape());
        auto const space  = kwk::as_shape(kumi::flatten_all(self->shape()));
        auto const locate = [ & ]
        { return self->accessor().locate(kumi::to_tuple(kumi::flatten_all(corner)), space); };
        auto const at = kwk::empty_domain(space) ? decltype(locate()) {} : locate();
        return kumi::map_index(
            [ & ](auto i, auto const& arg)
            {
              if constexpr(__::is_index_v<std::remove_cvref_t<decltype(arg)>>)
              {
                constexpr std::size_t axis = __::leading_rank_v<shape_t<Self>, decltype(i)::value>;
                auto const            k    = kumi::get<axis>(at);
                KIWAKU_ASSUME(
                    __::to_int64(k) >= 0 && __::to_int64(k) < __::to_int64(get<axis>(space)),
                    "[KIWAKU] - an index beside a slicer selects an element of the collection");
                return __::index_slicer {k};
              }
              else return kwk::to_slicer(arg);
            },
            args);
      }
    }

    // Resolve a position to a flat element offset : view's transform + traversal, or the finder
    // (key -> storage index) for an associative space.
    template<typename Self, typename Position>
    constexpr kwk::config::position_type resolve_index(this Self&& self,
                                                       Position&&  p) noexcept(path_nothrow)
    {
      // The space's addressing mode is the pack's own fact : an associative collection carries
      // a finder, an indexable one does not (the member is simply absent).
      if constexpr(kwk::__::collection_associative_v<Self>)
        return self->finder().resolve(kumi::get<0>(kumi::flatten_all(KIWAKU_FWD(p))));
      else if constexpr(requires { self->placement(); })
      {
        auto const at = self->accessor().locate(KIWAKU_FWD(p), self->shape());
        return self->accessor().curve(self->placement().global(at), self->region().extents());
      }
      else return self->accessor().resolve(KIWAKU_FWD(p), self->shape(), self->stride());
    }

    // Whether a read addresses the region axis by axis : its blocks are not linear in the flat
    // slot, and the space gives a position rather than a slot (no finder, no curve).
    static constexpr bool reads_by_axis = !kwk::__::collection_function_backed_v<collection> &&
                                          !kwk::__::collection_associative_v<collection> &&
                                          !accessor_t<collection>::parametric_sink &&
                                          !(... && __::linear_v<Opts>);

    // The read wiring : the resolved offset selects the generator terminal on a function-backed
    // space, or the topology over the blob on a memory-backed one.
    template<typename Self, typename Position>
    constexpr decltype(auto) resolve(this Self&& self, Position&& p) noexcept(path_nothrow)
    {
      // The value-sink fact decides the path : a function-backed collection carries a packed
      // callable, a memory-backed one does not (the member is simply absent).
      if constexpr(kwk::__::collection_function_backed_v<Self>)
        return self->generator()(self.resolve_index(KIWAKU_FWD(p)));
      else if constexpr(reads_by_axis)
        return self->topology()(self->storage().data(),
                                self->region(),
                                self->accessor().locate(KIWAKU_FWD(p), self->shape()),
                                self->stride());
      else if constexpr(kumi::concepts::product_type<value_type>)
        return self->topology()(
            self->storage().data(), self->region(), self.resolve_index(KIWAKU_FWD(p)));
      else return self->topology()(self->storage().data(), self.resolve_index(KIWAKU_FWD(p)));
    }

    // Partial indexing : fewer indices than flat `ndim` select an inner block — the structure
    // after consuming `K` front leaves, offset by the leading flattened strides.
    template<typename Self, typename... Is> constexpr auto inner_view(this Self&& self, Is... is)
    {
      constexpr auto K  = sizeof...(Is);
      constexpr auto N  = kumi::size_v<kumi::result::flatten_all_t<shape_t<Self>>>;
      // The consumed indices go through the stages of the parent as the leading ones of a full
      // index, whose last ones are the origin.
      auto const     at = [ & ]<std::size_t... I>(std::index_sequence<I...>)
      {
        auto const origin = self->accessor().base_origin();
        return self->accessor().locate(kumi::tuple {is..., ((void)I, origin)...},
                                       kwk::as_shape(kumi::flatten_all(self->shape())));
      }(std::make_index_sequence<N - K> {});
      auto offset_elements = kwk::__::positioned_dot(
          kumi::extract(at, kumi::index<0>, kumi::index<K>),
          kumi::extract(kumi::flatten_all(self->stride()), kumi::index<0>, kumi::index<K>));

      auto const inner_shp  = kwk::__::inner_shape<K>(self->shape());
      auto const inner_strd = kwk::__::inner_stride<K>(self->stride());
      // Rebuilt from an option bag, as `operator[]` : parent rides as a collection source, the
      // consumed block anchors the `offset`.
      return kwk::builder(kwk::options {kwk::source    = KIWAKU_FWD(self),
                                        kwk::of_shape  = inner_shp,
                                        kwk::of_stride = inner_strd,
                                        kwk::offset    = offset_elements});
    }
  };

  //====================================================================================================================
  /**
    @brief Deduction guide : decay the component arguments into the option pack

    Decays each so an lvalue argument does not inject reference types (an lvalue would
    otherwise bind the implicit guide's forwarding reference).

    @tparam Opts the (forwarded) component argument types.
  **/
  //====================================================================================================================
  template<typename... Opts>
  collection(Opts&&... opts) -> collection<std::unwrap_ref_decay_t<Opts>...>;

  //==================================================================================================================
  /**
    @brief Borrowed scalar view over field I of a product (SoA) collection

    Field I exposed as a scalar collection over its own fiber, aliasing the record view's bytes. A
    call on an owning rvalue, such as a temporary table, returns an expiring view, whose one use is
    the source of a table.

    @tparam I the field index within the record kind.
    @param collec the collection.

    ## Example:
    @include doc/soa.cpp
  **/
  //==================================================================================================================
  // Field views : ONE factory — the field's own (leaf-only) kind over a bare fiber at origin 0 :
  // the leaf origin folded into the source pointer, the parent's stride projected onto the leaf
  // (the flat walk reproduces the parent's per-leaf readout ; over an empty domain the walk is
  // unconstrained and the canonical stride is carried), the parent's order carried whole.
  template<std::size_t I, typename C>
    requires(concepts::collection<std::remove_cvref_t<C>>)
  [[nodiscard]] constexpr auto get(C&& collec)
  {
    // A field view over a parametric (space-filling curve) parent is refused : the curve emits
    // slots in the parent's storage unit, which the view's own scalar layout cannot interpret.
    static_assert(!accessor_t<std::remove_cvref_t<C>>::parametric_sink,
                  "[KIWAKU] - a field view over a parametric traversal is not yet supported : the "
                  "curve emits slots in the parent's storage unit, which the view's own layout "
                  "cannot read");
    using record_t   = value_type<std::remove_cvref_t<C>>;
    using field_t    = kumi::element_t<I, kwk::leaves_t<record_t>>;
    auto        off  = static_cast<std::size_t>(kwk::get<I>(collec->topology()).offset());
    auto* const base = collec->storage().data();
    auto const  opts = kwk::options {
        kwk::source    = base ? base + off : base,
        kwk::of_shape  = collec->shape(),
        kwk::of_stride = kwk::__::projected_stride<record_t, I>(
            collec->region().levels(), collec->shape(), collec->stride(), collec->order()),
        kwk::kind          = kwk::as<field_t>(),
        kwk::storage_order = collec->order(),
        topology           = kwk::__::fiber_t<field_t, 0> {},
        __::pipeline       = collec->accessor()};
    // A function-backed pack has no `storage()` : `get<I>` cannot form a field view over one.
    if constexpr(__::borrowable<C>) return kwk::builder(opts);
    else return __::expiring_view {kwk::builder(opts)};
  }
}

//======================================================================================================================
/* Tuple protocol : element I of a product collection is the view of its field I, as kwk::get. */
//======================================================================================================================
namespace std
{
  template<std::size_t I, typename... Opts>
    requires(kumi::concepts::product_type<typename kwk::collection<Opts...>::value_type> &&
             I < kumi::size_v<typename kwk::collection<Opts...>::value_type>)
  struct tuple_element<I, kwk::collection<Opts...>>
  {
    using type = decltype(kwk::get<I>(std::declval<kwk::collection<Opts...>&>()));
  };

  template<std::size_t I, typename... Opts>
    requires(kumi::concepts::product_type<typename kwk::collection<Opts...>::value_type> &&
             I < kumi::size_v<typename kwk::collection<Opts...>::value_type>)
  struct tuple_element<I, kwk::collection<Opts...> const>
  {
    using type = decltype(kwk::get<I>(std::declval<kwk::collection<Opts...> const&>()));
  };

  template<typename... Opts>
    requires(kumi::concepts::product_type<typename kwk::collection<Opts...>::value_type>)
  struct tuple_size<kwk::collection<Opts...>>
      : std::tuple_size<typename kwk::collection<Opts...>::value_type>
  {
  };
}
