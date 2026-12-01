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
  // its definition (pack-last parameter list, matching the definition).
  template<typename Kind, typename... Fibers> struct bundle_t;

  namespace __
  {
    // The TOPOLOGY identifier and its constant live in `fiber.hpp` : bundle and fiber_t share it,
    // so the builder's `get<__::topology>` finds either.

    //================================================================================================================
    // Product-kind storage layout : the splice of the record axis into the ordered spatial axes
    // (SoA first, AoS last, AoSoA penultimate) — an axes fact, never a bundle type parameter.
    //================================================================================================================

    // Byte geometry lives in `utility/layout/axes.hpp` : the axes are the byte-world authority, and
    // the bundle reuses `aligned_prefix` for its per-leaf origins.

    //================================================================================================================
    // Nested readout : one flat block per innermost group, blocks back-to-back at a common pitch,
    // decomposed by the axes' per-leaf `step<Shape>(index, elsize)`.
    //================================================================================================================

    // Byte origin of leaf I : `aligned_prefix` over a `W`-element group (`W` = 1 record run, the
    // shape's last flat extent, or `count`) — a `constant` or a runtime `std::size_t`.
    template<typename Kind, std::size_t I, typename Axes, concepts::shape Shp>
    constexpr auto leaf_origin(kwk::config::position_type count)
    {
      if constexpr(Axes::template nested_blocked<Shp>())
      {
        // Nested readout : the recursive group prefix, a compile-time constant independent of
        // count.
        return kwk::constant<nested_origin<Kind, I, block_count<Shp>() - 1, Shp>()> {};
      }
      else if constexpr(Axes::template blocked<Shp>())
      {
        // Blocked reading : `W` is the shape's last flat extent, a compile-time constant.
        constexpr std::size_t W = last_extent<Shp>();
        return kwk::constant<aligned_prefix<Kind, I>(W)> {};
      }
      else if constexpr(Axes::field_pos == Shp::flat_ndim)
      {
        // Record run : `W = 1`, a compile-time constant.
        return kwk::constant<aligned_prefix<Kind, I>(std::size_t {1})> {};
      }
      else return aligned_prefix<Kind, I>(count); // the flat walk : `W = count`, a runtime value
    }

    // One explicit fiber per origin value form : the type-carrying map reads each fiber's TYPE off
    // the product and forwards the origin to the fiber's ctor — the single normalization point.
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
    // Nested proxy : `operator()` returns a temporary value mirroring the bundle — a record/tuple
    // of references, re-nested from the flat depth-first tuple of per-leaf addresses.
    //================================================================================================================
    // Leaves consumed by elements `[0, I)` of `Parent` : the kumi fold of the first `I` elements'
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

    // One element's contribution : a leaf reference from `refs`, or a recursively nested product;
    // wrapped in its labeled field when `Parent` is a record.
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
          // By VALUE : capture_field on a non-const lvalue would bind a reference to the local
          // `nested`, dangling past this return.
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

    // Rebuild `Parent`'s nested structure (tuple or labeled record) from the flat leaf-reference
    // tuple, starting at leaf `Base` (consumes exactly `leaf_count_v<Parent>` entries).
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

    // The bundle TYPE of a product `E` region : one explicit fiber per flattened leaf at its
    // `leaf_origin` (an axes fact, so a bundle holds only its fibers).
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

    A `kumi::tuple` of per-leaf fibers, its only stored state; product-only, scalar: bare fiber.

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

    // Re-expose the inherited identity `operator()(topology_id)` : the 4-arg read below would hide
    // it, breaking the option bag's `field` requirement (the arities keep resolution unambiguous).
    using __::self_property<bundle_t<Kind, Fibers...>, __::topology_id>::operator();

    using kind_type   = Kind;

    //================================================================================================================
    /**
      @brief The (compile-time) sheaf of per-leaf fibers held by this bundle.

      A `kumi::tuple` of per-leaf fibers : the bundle's only stored state.
    **/
    //================================================================================================================
    using fibers_type = kumi::tuple<Fibers...>;

    // One origin VALUE FORM per fiber, normalized by the fiber's own ctor ; the default ctor
    // covers the fully-absorbed case, the explicit copy/move keep copies off that ctor.
    constexpr bundle_t() noexcept
        : fibers_type()
    {
    }
    constexpr bundle_t(bundle_t const&) noexcept = default;
    constexpr bundle_t(bundle_t&&) noexcept      = default;

    //================================================================================================================
    /**
      @brief Initializes the per-leaf fibers from their origin value forms.

      A static (absorbed) offset is validated and dropped, a dynamic one kept — the fiber's own
      ctor is the single normalization point.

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

      The shared read interface the collection calls, whether the topology is a bundle or a bare
      fiber. The cast runs here so it can reach the bundle through the collection's private bases.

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
      // Byte-domain walk : origins are byte counts, so offsets stay in the native
      // pointer-arithmetic type `ptrdiff_t` (a `size_type` element count would mis-scale them).
      return kumi::map([ & ](auto f) { return base + static_cast<std::ptrdiff_t>(f.offset()); },
                       static_cast<fibers_type const&>(static_cast<self_t const&>(self)));
    }

    //================================================================================================================
    /**
      @brief The flat depth-first tuple of *leaf references* of the `index`-th point

      Kept as REFERENCES (a `kumi::map` / `make_tuple` would decay them to copies) — the blob-side
      twin of `__::leaf_refs_of`.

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

      A tuple of per-field typed references, addressed by the axes' per-leaf `step` with each
      leaf's own size threaded in — the read takes no order argument.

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
      // Re-nest the flat leaf-reference tuple to mirror the kind's own structure — the one walk a
      // kumi algorithm cannot do.
      return kwk::__::build_nested<Kind, 0>(self.leaf_refs(base, index, ax, shp));
    }

    //================================================================================================================
    /**
      @brief Per-leaf addressing : the `J`-th flattened leaf at flat element `index`

      A reference to the `J`-th flattened leaf : every layout collapses into the axes' one
      `step` — the fiber owns the origin, the axes the index-dependent part.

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
    @brief The public bundle type (natural name of the property) : the sheaf of its explicit fibers.

    @tparam Kind the product kind the bundle paces.
    @tparam Fibers the per-leaf fiber types, one per flattened leaf of the kind.
  **/
  //==================================================================================================================
  template<typename Kind, typename... Fibers> using bundle = bundle_t<Kind, Fibers...>;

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
    @brief The bundle TYPE of a region of a PRODUCT `E` over `Shape` under the storage order `Order`

    One explicit fiber per flattened leaf at its `leaf_origin` (the axes select the rule).
    Product-only — a uniform (scalar) kind is `as_fiber_t<E>`.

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

    The `count`-indexed value of `as_bundle_t<E, Order, Shape>` : the storage order is a
    construction-time value consumed into the fibers' origin dimensions.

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
    // The per-leaf origin VALUE FORMS straight into the bundle's origins ctor : each fiber's own
    // ctor normalizes its form on its own offset slot.
    return [ & ]<std::size_t... I>(std::index_sequence<I...>)
    {
      return as_bundle_t<E, Order, Shape> {kwk::__::leaf_origin<E, I, ax_t, Shape>(count)...};
    }(std::make_index_sequence<__::leaf_count_v<E>> {});
  }
}

//======================================================================================================================
/* Tuple protocol : a bundle is a product of its per-field fibers ; `kumi::get<I>(bundle)` hands
   back the `I`-th fiber, off which callers pull `.offset()`. */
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
// Record-kind assertion via the inline variable `kumi::is_record_type_v` — never a struct
// specialization with `std::true_type`.
//======================================================================================================================
namespace kumi
{
  template<typename Kind, typename... Fibs>
    requires(kumi::concepts::record_type<Kind> && sizeof...(Fibs) == kumi::size_v<Kind>)
  inline constexpr bool is_record_type_v<kwk::bundle_t<Kind, Fibs...>> = true;
}
