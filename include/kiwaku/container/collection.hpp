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
    @brief The class of every collection, whose template parameters are its component types

    `kwk::table`, `kwk::view`, and `kwk::generator` return a `collection`. The builder assembles
    its pack `Opts` from their options. `kwk::table_t`, `kwk::view_t`, and `kwk::generator_t`
    name its type. The components are the [map components](@ref kwk_dev_map_components), in the
    [order of the pack](@ref kwk_dev_builder_pack) that the builder assembles.

    The one data member of the class derives from every type of `Opts`, and `operator->` returns a
    pointer to it. For a collection `c`, `c->m()` thus calls the member `m` that one of its
    components has, and does not compile when no component of the pack has that member:
      - `shape()`, `stride()`, `layout()`, `topology()`, `axes()`, `accessor()`, `kind()`, and
        `order()`, in every collection.
      - `storage()`, `region()`, `placement()`, `finder()`, and `generator()`, in a collection that
        has the component.

    The data member adds three functions:
      - `size()` returns `layout().size()`, the number of elements.
      - `cosize()` returns `layout().cosize()`, the number of slots the layout spans.
      - `indexes(d)` returns `accessor().indexes(d, shape())`. This `kwk::slicer` covers the
        positions along the flattened axis `d`, and a range-based `for` loop iterates over it. The
        class has neither `begin()` nor `end()`.

    The class declares four member types:
      - `impl_type`: the type of the data member.
      - `value_type`: the kind.
      - `size_type`: `kwk::config::size_type`.
      - `source_type`: `void`. Only `kwk::concepts::collection` uses it.

    Two constructors take one argument per component, and the builder alone calls them. The first
    initializes the data member. The second takes a `kwk::__::populate_t` and a callable before
    the components, initializes the data member without delegating to the first, and then calls
    the callable with the collection. An exception that the callable throws propagates out of the
    constructor, so the collection's destructor does not run, and the destruction of the data
    member releases a heap region.

    The class declares each special member twice, defaulted or written out, and a constant of
    `kwk::__::cell_lifetime` selects the declaration. The members written out are:
      - the destructor, which calls `kwk::__::destroy_cells`.
      - the copy constructor, which gives the copy new storage and a copy of every other
        component, and then calls `kwk::__::construct_cells`. For a
        [stack table](@ref kwk_dev_collection_factories), the new storage is a value-initialized
        blob. For a heap table, it is a region of `kwk::region_bytes` bytes that a copy of the
        source's allocator provides.
      - the move constructor, for a stack table with a leaf that is not trivially copyable. It
        works as the copy constructor does, except that it moves each leaf instead of copying it.
        The source's leaves keep their moved-from state until the source's destructor runs.
      - the copy assignment, which calls `kwk::__::assign_cells` for a stack table and assigns a
        copy for a heap table. After an exception, a heap table is unchanged, and a stack table
        keeps the leaves assigned before the exception, with every element alive.
      - the move assignment, which calls `kwk::__::assign_cells` for a stack table, and otherwise
        destroys the elements and moves the data member.

    Neither a full index nor a partial index is compared to the extents. Only the accessor's
    boundary determines whether a position designates an element.

    An overload of `operator[]` is `noexcept` when the conditions for its result hold:
      - an element:
          - the sink is not parametric.
          - the shape and the stride are constants.
          - the stages before the sink are `noexcept`. For an associative collection, the finder's
            `resolve` member is `noexcept` in place of this condition.
          - the callable of a function-backed collection is nothrow copy constructible and
            `noexcept` on a `kwk::config::position_type`.
      - a view of a partial index: the conditions of an element, and `kwk::__::linear_v` for the
        region.
      - a slice: the conditions of a partial index, and `kwk::__::is_nothrow_slicer_v` for each
        subscript that is not an index.

    @tparam Opts the component types.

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
        @brief Returns the number of elements, the product of the extents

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
        @brief Returns the number of slots that the layout spans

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
        @brief Returns the `kwk::slicer` over the positions of a flattened axis

        @tparam Dim the integral type of the axis rank.
        @param dim the axis rank.

        ## Example:
        @include doc/indexes.cpp
      **/
      //==================================================================================================================
      template<typename Dim> [[nodiscard]] constexpr decltype(auto) indexes(Dim dim) const noexcept
      {
        return this->accessor().indexes(dim, this->shape());
      }
    } properties;

    static constexpr bool generator_nothrow() noexcept
    {
      if constexpr(kwk::__::collection_function_backed_v<collection>)
        return noexcept(std::declval<collection&>()->generator()(kwk::config::position_type {0}));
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
        return accessor_of_t<collection>::template stages_nothrow<std::remove_cvref_t<
            decltype(kwk::as_shape(kumi::flatten_all(std::declval<shape_of_t<collection>>())))>>;
    }

    // Nothrow unless the carried sink is parametric, a carried stage or terminal (generator,
    // finder) throws, or the geometry is dynamic.
    static constexpr bool path_nothrow =
        !accessor_of_t<collection>::parametric_sink && stages_nothrow() && generator_nothrow() &&
        finder_nothrow() && concepts::fully_static<shape_of_t<collection>> &&
        concepts::fully_static<stride_of_t<collection>>;

    // A slice and a partial index are nothrow when the window guard of a blocked region cannot
    // fire either.
    static constexpr bool rebase_nothrow = path_nothrow && (... && __::linear_v<Opts>);

  public:
    using impl_type  = properties_t;

    using size_type  = typename impl_type::size_type;
    using value_type = typename std::remove_cvref_t<
        decltype(std::declval<impl_type const&>().kind())>::element_type;
    using source_type                   = void;

    //==================================================================================================================
    /**
      @brief The number of extents in the flattened shape

      For a nested shape, `ndim` counts each inner extent, and is 3 for the shape
      `{3_c, kwk::shape {2_c, 2_c}}`. A shape without extents has an `ndim` of 0, and its
      collection has one element.
    **/
    //==================================================================================================================
    static constexpr size_type ndim     = impl_type::ndim;

    //==================================================================================================================
    /**
      @brief The size in bytes of the kind, `sizeof(value_type)`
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
      @brief Returns a pointer to the data member, whose type derives from every component

      The pointer is a pointer to `const` for a `const` collection.

      @return a pointer to the data member.
    **/
    //==================================================================================================================
    constexpr impl_type*       operator->() noexcept { return &properties; }
    constexpr impl_type const* operator->() const noexcept { return &properties; }

    //==================================================================================================================
    /**
      @brief Returns the bag that describes the collection as a source

      The bag contains, in this order:
        - `kwk::source`, a `kwk::__::collection_source_option` that stores a pointer to the
          collection.
        - `kwk::kind`, `kwk::of_shape`, `kwk::of_stride`, and `kwk::storage_order`, with the
          collection's kind, shape, stride, and storage order.
        - the collection's pipeline.
        - `kwk::finder` and `kwk::callable`, when the pack has them.

      The builder calls the function for a bag whose source is a collection, and merges the options
      of the call over the bag that the function returns. A
      [view over a collection](@ref kwk_dev_builder_view) thus has its source's kind, storage
      order, and accessor.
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
                       __::accessor       = self->accessor()};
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
      @brief Returns the element, the view, or the slice at a position given as a product type

      The overload calls `operator[]` with the top-level members of the position, one level of
      nesting per call, so the members of `kumi::tuple {_, 1, _}` select the slicer overload.

      The position is a product type that does not model `kwk::concepts::slicer`. One of the
      following conditions also holds:
        - its leaves are integral or wildcards.
        - it models `kwk::concepts::position`, and the accessor has a continuous stage.
        - it models `kwk::concepts::position`, the collection is associative, and the position
          has at least `ndim` members.

      @tparam T the position type.

      ## Example:
      @include doc/matrix.cpp
    **/
    //==================================================================================================================
    template<typename Self, typename T>
      requires(kumi::concepts::product_type<std::remove_cvref_t<T>> &&
               !kwk::concepts::slicer<std::remove_cvref_t<T>> &&
               (__::subscript_position_v<std::remove_cvref_t<T>> ||
                (kwk::concepts::position<std::remove_cvref_t<T>> &&
                 (accessor_of_t<Self>::continuous ||
                  (__::collection_associative_v<collection> &&
                   kumi::size_v<std::remove_cvref_t<T>> >= ndim)))))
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
      @brief Returns the element at a full index, or the view of the elements that a partial index
             selects

      With at least `ndim` indices, the overload returns the element:
        - `T&` for a scalar kind `T`, or `T const&` when `storage().data()` returns a
          `std::byte const*`.
        - for a record, a `kumi::tuple` or a record of references to the leaves, nested like the
          kind: `kumi::tuple<int&, double&>` for the kind `kumi::tuple<int, double>`.
        - for a function-backed collection, the value that the callable returns.

      With fewer indices, it returns the view of the elements whose first coordinates are the
      indices. On a temporary table, this view is a `kwk::__::expiring_view`, whose only use is as
      the source of a table.

      Each index is an arithmetic value for which `kwk::__::is_index_v` is true. One of the
      following conditions also holds:
        - the indices are integral.
        - the accessor has a continuous stage.
        - the collection is associative and receives at least `ndim` indices, the first of which
          is the key.

      A collection with a parametric sink takes at least `ndim` indices. No constraint bounds the
      number of indices: an associative collection reads the first and ignores the others, and an
      indexable collection given more than `ndim` indices fails to compile in the body.

      ## Example:
      @include doc/matrix.cpp
    **/
    //==================================================================================================================
    template<typename Self, kwk::concepts::arithmetic_value... Is>
      requires(sizeof...(Is) >= 1 && (... && __::is_index_v<Is>) &&
               !(accessor_of_t<Self>::parametric_sink && sizeof...(Is) < ndim) &&
               ((... && __::integral_position<Is>) || accessor_of_t<Self>::continuous ||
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
      @brief Returns the view of a slice, from one slicer or index per top-level extent

      The overload takes one subscript per top-level extent of the shape, whereas `ndim` counts the
      flattened extents: over the shape `{2_c, 2_c, kwk::shape {2_c, 2_c}}`, `t[1, 0, _]` takes
      three subscripts and `ndim` is 4. Each subscript models `kwk::concepts::slicer`, or is a
      floating index of a collection with a continuous stage, and at least one is not an index.

      The overload requires a collection with a parametric sink to have a scalar kind and no
      finder, and not to be a temporary table.

      The bounds of a slicer count the elements of the dimension from `0`, whatever the base index
      of the collection. An index beside a slicer is an index of the collection, which the base
      index and the boundary apply to, and its dimension has the extent `1` in the slice. It selects
      an element of the collection: the behavior is undefined if it is in the halo of a boundary.

      A slice of a temporary table is a `kwk::__::expiring_view`, whose only use is as the source
      of a table.

      @tparam S the subscript types, one per top-level extent.

      ## Example:
      @include doc/slicer.cpp
    **/
    //==================================================================================================================
    template<typename Self, typename... S>
      requires((!accessor_of_t<Self>::parametric_sink ||
                (!kumi::concepts::product_type<value_type> &&
                 !__::collection_associative_v<collection> && __::borrowable<Self>)) &&
               sizeof...(S) == kumi::size_v<shape_of_t<Self>> && !(... && __::is_index_v<S>) &&
               (... && (kwk::concepts::slicer<S> ||
                        (accessor_of_t<Self>::continuous && __::is_index_v<S>))))
    constexpr auto operator[](this Self&& self, S&&... s) noexcept(
        rebase_nothrow && (... && (__::is_index_v<S> || __::is_nothrow_slicer_v<S>)))
    {
      if constexpr(accessor_of_t<Self>::parametric_sink) return self.placed_view(s...);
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
    //! @brief Builds the slice of a collection whose traversal follows a curve
    //!
    //! The slice is a view over the region of the collection, with a placement that locates the
    //! slice in that region.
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

    //! @brief Converts each subscript to a slicer, and an index to the `index_slicer` of the
    //!        0-based coordinate that the pipeline stages compute for it
    template<typename Self, typename... S> constexpr auto slicers(this Self&& self, S const&... s)
    {
      if constexpr((... && !__::is_index_v<S>)) return kumi::tuple {kwk::to_slicer(s)...};
      else
      {
        constexpr auto N       = kumi::size_v<kumi::result::flatten_all_t<shape_of_t<Self>>>;
        auto const     origins = self->accessor().template base_origins<N>();
        auto const     args    = kumi::forward_as_tuple(s...);
        auto const     corner  = kumi::map_index(
            [ & ](auto i, auto const& arg)
            {
              constexpr std::size_t top  = decltype(i)::value;
              constexpr std::size_t axis = __::leading_rank_v<shape_of_t<Self>, top>;
              using dim_t                = std::remove_cvref_t<decltype(get<top>(self->shape()))>;
              if constexpr(kumi::concepts::product_type<dim_t>)
                return [ & ]<std::size_t... J>(std::index_sequence<J...>)
                {
                  return kumi::tuple {get<axis + J>(origins)...};
                }(std::make_index_sequence<kumi::size_v<kumi::result::flatten_all_t<dim_t>>> {});
              else if constexpr(__::is_index_v<std::remove_cvref_t<decltype(arg)>>) return arg;
              else return get<axis>(origins);
            },
            args);
        auto const space  = kwk::as_shape(kumi::flatten_all(self->shape()));
        auto const locate = [ & ]
        { return self->accessor().locate(kumi::to_tuple(kumi::flatten_all(corner)), space); };
        auto const at = kwk::empty_domain(space) ? decltype(locate()) {} : locate();
        return kumi::map_index(
            [ & ](auto i, auto const& arg)
            {
              if constexpr(__::is_index_v<std::remove_cvref_t<decltype(arg)>>)
              {
                constexpr std::size_t axis =
                    __::leading_rank_v<shape_of_t<Self>, decltype(i)::value>;
                auto const k = kumi::get<axis>(at);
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
                                          !accessor_of_t<collection>::parametric_sink &&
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
      constexpr auto K      = sizeof...(Is);
      constexpr auto N      = kumi::size_v<kumi::result::flatten_all_t<shape_of_t<Self>>>;
      // The consumed indices go through the stages of the parent as the leading ones of a full
      // index, whose last ones are the origin.
      auto const     space  = kwk::as_shape(kumi::flatten_all(self->shape()));
      auto const     locate = [ & ]<std::size_t... I>(std::index_sequence<I...>)
      {
        auto const origins = self->accessor().template base_origins<N>();
        return self->accessor().locate(kumi::tuple {is..., get<K + I>(origins)...}, space);
      };
      using seq_t   = std::make_index_sequence<N - K>;
      auto const at = kwk::empty_domain(space) ? decltype(locate(seq_t {})) {} : locate(seq_t {});
      auto       offset_elements = kwk::__::positioned_dot(
          kumi::extract(at, kumi::index<0>, kumi::index<K>),
          kumi::extract(kumi::flatten_all(self->stride()), kumi::index<0>, kumi::index<K>));

      auto const inner_shp  = kwk::__::inner_shape<K>(self->shape());
      auto const inner_strd = kwk::__::inner_stride<K>(self->stride());
      // Rebuilt from an option bag, as `operator[]` : parent rides as a collection source, the
      // consumed block anchors the `offset`.
      return kwk::builder(kwk::options {kwk::source       = KIWAKU_FWD(self),
                                        kwk::of_shape     = inner_shp,
                                        kwk::of_stride    = inner_strd,
                                        kwk::offset       = offset_elements,
                                        kwk::__::accessor = self->accessor().template inner<K>()});
    }
  };

  //====================================================================================================================
  /**
    @brief Deduction guide that decays each component type

    Each pack type is the `std::unwrap_ref_decay_t` of its argument type, so a component given as
    an lvalue adds no reference type to the pack.

    @tparam Opts the argument types.
  **/
  //====================================================================================================================
  template<typename... Opts>
  collection(Opts&&... opts) -> collection<std::unwrap_ref_decay_t<Opts>...>;

  //==================================================================================================================
  /**
    @brief Returns the view over the leaf `I` of a collection of records

    The view's kind is the leaf type, and the view reads the bytes of `collec`. `I` is the rank of
    the leaf in the flattened kind, counted in the order in which `kwk::leaves_t` lists the leaves.
    The builder receives:
      - `kwk::source`: the storage pointer of `collec`, advanced by the origin of the leaf.
      - the shape, the storage order, and the accessor of `collec`.
      - `kwk::of_stride`: the result of `kwk::__::projected_stride`, in elements of the leaf.
      - the topology `kwk::__::fiber_t<Field, 0>`, with `Field` the leaf type.

    A collection with a parametric sink fails a `static_assert`. A scalar collection or a generator
    satisfies the constraint `kwk::concepts::collection` and fails to compile in the body, which
    reads a bundle, a region, and a storage. On a temporary table, the call returns a
    `kwk::__::expiring_view`, whose only use is as the source of a table.

    `std::tuple_size` and `std::tuple_element` are specialized for a collection of records. The
    size is the number of fields of the kind, and element `I` has the type that `kwk::get<I>`
    returns for an lvalue. For a flat record, `auto& [x, y] = c` binds `x` and `y` to the field
    views of `c`. `auto [x, y] = t` does not compile for a table `t`.

    @tparam I the rank of the leaf in the flattened kind.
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
    static_assert(!accessor_of_t<std::remove_cvref_t<C>>::parametric_sink,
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
        __::accessor       = collec->accessor()};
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
