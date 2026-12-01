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
    // The empty slot markers : the read path branches on them, never on member presence.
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
    @brief The concrete collection type built by `kwk::table` / `kwk::view`.

    The assembly of the library's component types, one `kwk::__::no_*` marker per empty slot.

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
        @brief Total number of elements : the product of the shape's extents (the layout's
        element count, so `collection->size()` is unambiguous).

        ## Example:
        @include doc/container.cpp
      **/
      //==================================================================================================================
      [[nodiscard]] KWK_ABI constexpr auto size() const noexcept { return this->layout().size(); }

      //==================================================================================================================
      /**
        @brief Size of the region the collection reads from (>= `size()` for non-compact layouts).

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

    // The read types, settled off the stored bag : the accessor plus the (axes, shape, stride)
    // triple the re-base gates check at the type level.
    using accessor_t = std::remove_cvref_t<decltype(properties.accessor())>;
    using axes_t     = std::remove_cvref_t<decltype(properties.axes())>;
    using shape_t    = std::remove_cvref_t<decltype(properties.shape())>;
    using stride_t   = std::remove_cvref_t<decltype(properties.stride())>;

  public:
    // The slot facts : a slot holds `__::no_*` iff the space carries none — pack containment
    // IS the slot test, read directly by the builder's collection route.
    static constexpr bool has_finder    = !(std::is_same_v<Opts, __::no_finder> || ...);
    static constexpr bool has_generator = !(std::is_same_v<Opts, __::no_callable> || ...);

  private:
    // Nothrow of the value terminal : the read copies the generator out and invokes it, so a
    // throwing — or non-nothrow-copyable — callable drops the guarantee.
    static constexpr bool generator_nothrow() noexcept
    {
      if constexpr(has_generator)
      {
        using C = std::remove_cvref_t<decltype(std::declval<collection&>()->generator())>;
        // Probe the exact index the read hands the terminal, so a type-sensitive callable
        // reports the throwability of the call the path actually makes.
        return std::is_nothrow_copy_constructible_v<C> &&
               noexcept(std::declval<C&&>()(kwk::config::position_type {0}));
      }
      else return true;
    }

    // Nothrow of the key-addressed terminal : a throwing finder strategy drops the guarantee ;
    // an indexable space (empty-state finder) stays vacuously nothrow.
    static constexpr bool finder_nothrow() noexcept
    {
      if constexpr(has_finder)
      {
        using F = std::remove_cvref_t<decltype(std::declval<collection&>()->finder())>;
        return noexcept(std::declval<F&>().resolve(std::declval<typename F::key_type>()));
      }
      else return true;
    }

    // Nothrow of the re-base routes : the blocked-rebase gate and the canonical-stride backstop
    // (dynamic geometry only) are its only throw sources.
    static constexpr bool rebase_nothrow() noexcept
    {
      return (!axes_t::template blocked<shape_t>() || axes_t::template nested_blocked<shape_t>()) &&
             (concepts::fully_static<shape_t> && concepts::fully_static<stride_t>);
    }

    // The read/write/resolve path : nothrow unless the sink is parametric or a carried terminal
    // (generator / finder) throws ; the slice / partial-index routes additionally re-base.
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
      @brief Read the value at a position given as a tuple of indices

      Spreads a `kumi::tuple` over the scalar `operator[]` ; slicers route to the slicing overload.

      @tparam T the position (product of indices) type.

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
      @brief Read the value at a scalar position

      Resolves the indices into a flat offset — the finder first on an associative space — then
      reads the storage or the generator terminal.

      @include doc/matrix.cpp
    **/
    //==================================================================================================================
    template<typename Self, kwk::concepts::arithmetic_value... Is>
      requires(sizeof...(Is) >= 1 && !(accessor_t::parametric_sink && sizeof...(Is) < ndim))
    constexpr decltype(auto) operator[](this Self&& self, Is... is) noexcept(path_nothrow)
    {
      if constexpr(sizeof...(Is) < ndim) return self.inner_view(is...);
      else return self.resolve((kumi::tuple {is...}));
    }

    //==================================================================================================================
    /**
      @brief Write a value at a scalar integral position

      Enabled only for writable storage + accessor (a generator-backed accessor has nothing to write
    to).

      @param is the indices the value is written at.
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
      @brief Slice the collection with one or more slicers

      A slicer yields a sub-collection re-pointed to the sliced offset, reduced shape and stride.

      @tparam S the slicer types, one per selected dimension.

      ## Example:
      @include doc/slicer.cpp
    **/
    //==================================================================================================================
    template<typename Self, kwk::concepts::slicer... S>
      requires(!accessor_t::parametric_sink)
    constexpr auto operator[](this Self&& self, S&&... s) noexcept(path_nothrow)
    {
      auto const [ position, subl ] = self->layout()[ KWK_FWD(s)... ];
      // Start coords widen to the flat domain before the fold : a per-term `start * stride`
      // must not run in the (32-bit) size domain.
      auto offset_elements          = kwk::__::positioned_dot(position, self->stride());
      // Rebase : the parent rides as a COLLECTION SOURCE (`kwk::source = self`), the shape /
      // stride explicit, the sliced offset anchoring the flat element domain.
      return kwk::builder(kwk::options {kwk::source    = KWK_FWD(self),
                                        kwk::of_shape  = subl.shape(),
                                        kwk::of_stride = subl.stride(),
                                        kwk::offset    = offset_elements});
    }

  private:
    // Write helper : resolve the position (view+traversal, or finder), then assign through the
    // topology ; only reachable under `writable_storage`.
    template<typename Self, typename Position, typename Value>
      requires(concepts::writable_storage<Self>)
    constexpr void set(this Self&& self, Position&& p, Value const& value) noexcept(path_nothrow)
    {
      // Typed write-through : uniform gives a `value_type&`, product the record-of-references
      // proxy forwarding into every per-leaf fiber — no const_cast needed.
      self->topology()(
          self->storage().data(), self.resolve_index(KWK_FWD(p)), self->axes(), self->shape()) =
          value;
    }

    // Resolve a position to a flat element offset : view's transform + traversal, or the finder
    // (key -> storage index) for an associative space.
    template<typename Self, typename Position>
    constexpr kwk::config::position_type resolve_index(this Self&& self,
                                                       Position&&  p) noexcept(path_nothrow)
    {
      // The finder slot's empty state IS the addressing mode : finder = associative,
      // empty = indexable.
      if constexpr(has_finder)
        return self->finder().resolve(kumi::get<0>(kumi::flatten_all(KWK_FWD(p))));
      else return self->accessor().resolve(KWK_FWD(p), self->shape(), self->stride());
    }

    // The read wiring : the resolved offset selects the generator terminal on a function-backed
    // space, or the topology over the blob on a memory-backed one.
    template<typename Self, typename Position>
    constexpr decltype(auto) resolve(this Self&& self, Position&& p) noexcept(path_nothrow)
    {
      auto const idx = self.resolve_index(KWK_FWD(p));
      if constexpr(has_generator) return self->generator()(idx);
      else return self->topology()(self->storage().data(), idx, self->axes(), self->shape());
    }

    // Partial indexing : fewer indices than flat `ndim` select an inner block — the structure
    // after consuming `K` front leaves, offset by the leading flattened strides.
    template<typename Self, typename... Is> constexpr auto inner_view(this Self&& self, Is... is)
    {
      constexpr auto K  = sizeof...(Is);
      // The consumed indices are logical : the sub-view inherits the parent pipeline, so each is
      // translated by the parent's base origin before the dot with the leading strides.
      auto const     b0 = [ & ]()
      {
        if constexpr(accessor_t::has_base)
          return static_cast<kwk::config::position_type>(get<0>(self->accessor().base().self()));
        else return kwk::config::position_type {0};
      }();
      // REAL leaves truncate toward zero BEFORE the fold (no continuous front gate on a sub-view).
      auto offset_elements = kwk::__::positioned_dot(
          kumi::tuple {static_cast<kwk::config::position_type>(is) - b0...},
          kumi::extract(kumi::flatten_all(self->stride()), kumi::index<0>, kumi::index<K>));

      auto const inner_shp  = kwk::__::inner_shape<K>(self->shape());
      auto const inner_strd = kwk::__::inner_stride<K>(self->stride());
      // Rebuilt from an option bag, as `operator[]` : parent rides as a collection source, the
      // consumed block anchors the `offset`.
      return kwk::builder(kwk::options {kwk::source    = KWK_FWD(self),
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

    Field I exposed as a scalar collection over its own fiber, aliasing the record view's bytes.

    @tparam I the field index within the record kind.
    @param collec the collection.

    ## Example:
    @include doc/soa.cpp
  **/
  //==================================================================================================================
  // Field views : ONE factory — the field's own (leaf-only) kind over a bare fiber at origin 0
  // carrying the field's leaf index (built here, never re-derived), the parent's axes kept whole.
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
    // A function-backed pack has no `storage()` : `get<I>` cannot form a field view over one.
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
