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
#include <kiwaku/utility/topology/trivialization.hpp>

#include <kumi/kumi.hpp>

#include <cstddef>
#include <type_traits>

namespace kwk
{
  namespace __
  {
    // Forward declaration : the `__` machinery below (`as_bundle_of`) names the bundle type before
    // its definition. Kind, interleaving, pack-last fibers — matching the definition.
    template<typename Kind, typename Interleaving, typename... Fibers> struct bundle_t;

    // The TOPOLOGY option identifier (`topology_id`) and its `topology` constant live in
    // `topology/fiber.hpp` (the more fundamental backend, included first).

    //================================================================================================================
    // Storage layout (SoA / AoS / AoSoA) is the order's INTERLEAVING : how the record's leaves
    // are grouped over the space's extents. The order is a CONSTRUCTION-TIME VALUE.
    //================================================================================================================

    // The byte-geometry facts (the aligned prefix fold `aligned_prefix`, the per-leaf steps,
    // origins and region sizes) live in the trivialization (`topology/trivialization.hpp`).

    //================================================================================================================
    // Shape-driven (nested) geometry — the bundle's nested read path.
    // A NESTED shape nests its extents (`shape{4_c, 4_c, shape{2_c, 2_c}}`).
    //================================================================================================================

    // The per-leaf origin VALUE FORM (a `constant<V>` for an absorbed origin, a runtime
    // `std::size_t` for a stored one) is the trivialization's `origin<Record, J, Inter, Shp>`.

    // Build the bundle's fiber tuple from the per-leaf origin value forms : the kumi map over
    // the fiber product (a type carrier, values ignored) forwards each origin to the fiber's ctor.
    template<typename Fibers, typename... Offs> constexpr auto build_bundle(Offs&&... offs)
    {
      return kumi::map(
          [ & ](auto const& fib, auto&& off)
          {
            using F = std::remove_cvref_t<decltype(fib)>;
            return F {typename F::element_type {}, KIWAKU_FWD(off)};
          },
          Fibers {},
          kumi::tuple {KIWAKU_FWD(offs)...});
    }

    //================================================================================================================
    // Nested proxy : accessing a product kind returns a *temporary value that mirrors the user's
    // bundle* — a tuple/record of references nested to match `Kind`'s own nesting.
    //================================================================================================================
    // Compile-time count of flattened leaves consumed by elements `[0, I)` of `Parent` (0 if
    // I == 0) : the kumi fold of `leaf_count_v` over the first `I` elements.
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
    // leaf-reference tuple `refs`), or a recursively nested structure for an inner product.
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
    // reference tuple `refs`, starting at leaf index `Base`.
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

    // The INTERLEAVING a TOPOLOGY or an ORDER paces under : the carriers self-describe through
    // their OWN `interleaving` member, so ONE trait serves the three.
    template<typename T> struct interleaving_of
    {
      using type = soa;
    };
    template<typename T>
      requires requires { typename T::interleaving; }
    struct interleaving_of<T>
    {
      using type = typename T::interleaving;
    };

    // The BUNDLE TYPE of a region of a PRODUCT `E` over `Shape` under the storage order `Order` :
    // the single TYPE computation behind `make_bundle` (its value-level twin).
    template<typename E, typename Order, typename Shape, typename Is> struct as_bundle_of;
    template<typename E, typename Order, typename Shape, std::size_t... I>
    struct as_bundle_of<E, Order, Shape, std::index_sequence<I...>>
    {
      static_assert(kumi::concepts::product_type<E>,
                    "as_bundle_t is product-only : a uniform (scalar) kind is the bare fiber "
                    "as_fiber_t<E>, not a bundle");
      // The arrangement the bundle paces under : the order's interleaving, named once on the
      // bundle — the per-leaf read (`get<J>`) keys off it and the kind, the fibers carry only
      // their origins.
      using inter_t = typename __::interleaving_of<std::remove_cvref_t<Order>>::type;
      using type    = bundle_t<
          E,
          inter_t,
          __::fiber_t<kumi::element_t<I, leaves_t<E>>,
                      as_dimension_v<decltype(origin<E, I, inter_t, Shape>(Shape {},
                                                                           std::size_t {0}))>>...>;
    };

    //==================================================================================================================
    /**
      @ingroup topology
      @brief The sheaf over a shared blob : the record's interleaving, one fiber per flattened
             leaf of the kind.

      The bundle paces the record under its own interleaving (the arrangement is a fact of the
      sheaf, never of its leaves) ; its stored state is a `kumi::tuple` of per-leaf fibers, each
      carrying only its origin.

      ## Example:
      @include doc/soa.cpp
    **/
    //==================================================================================================================
    template<typename Kind, typename Interleaving, typename... Fibers>
    struct KIWAKU_STRUCT_ABI bundle_t
        : __::self_property<bundle_t<Kind, Interleaving, Fibers...>, __::topology_id>
        , kumi::tuple<Fibers...>
    {
      static_assert(kumi::concepts::product_type<Kind>,
                    "bundle_t is product-only : a uniform (scalar) kind is the bare fiber "
                    "as_fiber_t<Kind>, never a one-fiber bundle");

      // Re-expose the inherited identity `operator()(topology_id)` : the read `operator()` below
      // would otherwise hide it, breaking the option bag's `kumi::concepts::field` requirement.
      using __::self_property<bundle_t<Kind, Interleaving, Fibers...>, __::topology_id>::operator();

      using kind_type    = Kind;

      //================================================================================================================
      /**
        @brief The (compile-time) sheaf of per-leaf fibers held by this bundle.
      **/
      //================================================================================================================
      using fibers_type  = kumi::tuple<Fibers...>;

      // The interleaving this bundle paces under : the self-description the interleaving trait
      // reads, the fact the per-leaf read (`get<J>`) keys off.
      using interleaving = Interleaving;

      // The bundle is a trivial value : default the copy/move. These explicit copy/move
      // declarations keep a copy of the bundle from ever being routed through the origins ctor.
      constexpr bundle_t() noexcept
          : fibers_type()
      {
      }
      constexpr bundle_t(bundle_t const&) noexcept = default;
      constexpr bundle_t(bundle_t&&) noexcept      = default;

      //================================================================================================================
      /**
        @brief Initializes the per-leaf fibers from their origin value forms.

        The fiber's own ctor normalizes each form.

        @tparam Offs the origin value form types, one per fiber.
        @param offs the per-leaf origin value forms.
      **/
      //================================================================================================================
      template<typename... Offs>
        requires(sizeof...(Offs) == sizeof...(Fibers))
      constexpr bundle_t(Offs&&... offs) noexcept(
          std::is_nothrow_constructible_v<fibers_type, Fibers...>)
          : fibers_type(__::build_bundle<fibers_type>(KIWAKU_FWD(offs)...))
      {
      }

      //================================================================================================================
      /**
        @brief Exposes the bundle as its own topology

        The shared read interface the collection calls uniformly, whether the topology is a bundle
        or a bare fiber.

        @tparam Self the bundle's own type (value, lvalue or rvalue reference).
        @param self the bundle to expose.
        @return the bundle itself, forwarded with the value category of `self`.
      **/
      //================================================================================================================
      template<typename Self>
      [[nodiscard]] KIWAKU_ABI constexpr decltype(auto) topology(this Self&& self) noexcept
      {
        using self_t = __::copy_cvref_t<Self, bundle_t>;
        return kwk::__::forward_like<Self>(static_cast<self_t&>(self));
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

        \f$(x_k^{(1)}, \ldots, x_k^{(\lvert R \rvert)})\f$ with each leaf \f$x_k^{(J)} = * (D_J +
        \sigma_J(k))\f$, resolved by the bundle's single `get<I>` formula, each reference kept (a
        `kumi::map` / `kumi::make_tuple` would decay them to values).

        @tparam Self the self type.
        @tparam Base the base pointer type.
        @tparam Axes the (spatial) axes, threaded for interface uniformity.
        @tparam Shp the shape of the space.
        @param base the blob base pointer.
        @param index the flat element index to address.
        @param ax the space's axes (unused by the byte readout).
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

        A structured value of per-field typed references, the flat depth-first tuple of references
        re-nested to mirror `Kind`'s own nesting.

        @tparam Self the self type.
        @tparam Base the base pointer type.
        @tparam Axes the (spatial) axes, threaded for interface uniformity.
        @tparam Shp the shape of the space.
        @param base the blob base pointer.
        @param index the flat element index to address.
        @param ax the space's axes (unused by the byte readout).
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
        (void)ax; // the spatial axes are identity only : the byte readout keys off the bundle's
                  // kind and its interleaving

        // The flat depth-first tuple of *leaf references* (`leaf_refs`) is re-nested to mirror
        // the kind's own structure.
        return kwk::__::build_nested<Kind, 0>(self.leaf_refs(base, index, ax, shp));
      }

      //================================================================================================================
      /**
        @brief Per-leaf addressing : the `J`-th flattened leaf at flat element `index`

        \f$x_k^{(J)} = * (D_J + \sigma_J(k))\f$: a reference (mutable or const, carried by `Base`)
      to the `J`-th flattened leaf, the origin \f$D_J\f$ the fiber's own and \f$\sigma_J\f$ the
        trivialization's per-leaf readout.

        @tparam J the index of the flattened leaf.
        @tparam Self the self type.
        @tparam Base the base pointer type.
        @tparam Axes the (spatial) axes, threaded for interface uniformity.
        @tparam Shp the shape of the space.
        @param base the blob base pointer.
        @param index the flat element index to address.
        @param ax the space's axes (unused by the byte readout).
        @param shp the shape value (the readout's radices and block length).
        @return a reference to the leaf's element at `index`.
      **/
      //================================================================================================================
      template<std::size_t J, typename Self, typename Base, typename Axes, concepts::shape Shp>
      constexpr decltype(auto) get(this Self&                 self,
                                   Base*                      base,
                                   kwk::config::position_type index,
                                   Axes const&                ax,
                                   Shp const&                 shp) noexcept
      {
        (void)ax; // the axes are identity only — the readout keys off the bundle's interleaving
        return kumi::get<J>(static_cast<fibers_type const&>(self))
            .resolve(base, kwk::__::step<Kind, J, Interleaving, Shp>(shp, index));
      }

      template<typename CharT, typename Traits>
      friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                           bundle_t const&) noexcept
      {
        return os << "Bundle";
      }
    };
  } // namespace __

  //==================================================================================================================
  /**
    @ingroup topology
    @brief The public bundle type (natural name of the property) : the sheaf of its explicit
           fibers under its interleaving.

    @tparam Kind the product kind the bundle paces.
    @tparam Interleaving the interleaving the bundle paces the record under.
    @tparam Fibers the per-leaf fiber types, one per flattened leaf of the kind.
  **/
  //==================================================================================================================
  template<typename Kind, typename Interleaving, typename... Fibers>
  using bundle = __::bundle_t<Kind, Interleaving, Fibers...>;

  namespace __
  {
    // The RECORD a TOPOLOGY paces : the bare fiber's own record, the bundle's kind. The public
    // extraction is `kwk::topology_record_t` (container/traits.hpp).
    template<typename Topology> struct topology_record_of
    {
      using type = typename std::remove_cvref_t<Topology>::record;
    };
    template<typename Kind, typename Inter, typename... Fibs>
    struct topology_record_of<kwk::bundle<Kind, Inter, Fibs...>>
    {
      using type = Kind;
    };
  }

  // Field topology access : the free `get<I>(topology)` (found by ADL) hands back the
  // `I`-th self-describing fiber of a product bundle.
  //==================================================================================================================
  /**
    @ingroup topology
    @brief Free `get<I>(topology)` : the `I`-th self-describing fiber of a product bundle.

    Found by ADL ; the canonical topology-level fiber access (`get<I>(self->topology())`).

    @tparam I the index of the flattened leaf.
    @tparam Kind the product kind the bundle paces.
    @tparam Inter the interleaving the bundle paces the record under.
    @tparam Fibs the per-leaf fiber types.
    @param b the bundle.
    @return the `I`-th self-describing fiber of `b`.
  **/
  //==================================================================================================================
  template<std::size_t I, typename Kind, typename Inter, typename... Fibs>
  constexpr decltype(auto) get(bundle<Kind, Inter, Fibs...> const& b) noexcept
  {
    return kumi::get<I>(static_cast<typename bundle<Kind, Inter, Fibs...>::fibers_type const&>(b));
  }

  template<std::size_t I, typename Kind, typename Inter, typename... Fibs>
  constexpr decltype(auto) get(bundle<Kind, Inter, Fibs...>& b) noexcept
  {
    return kumi::get<I>(static_cast<typename bundle<Kind, Inter, Fibs...>::fibers_type&>(b));
  }

  //==================================================================================================================
  /**
    @ingroup topology
    @brief The bundle TYPE of a region of a PRODUCT `E` over `Shape` under the storage order
           `Order`

    The single TYPE computation behind `make_bundle` (which builds the value of this very type).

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

    @tparam E the product kind.
    @tparam Order the storage order option type.
    @tparam Shape the shape of the region.
    @param shp the shape of the region.
    @param span the block length (W) of the region.
    @return the `bundle` topology of the region.
  **/
  //==================================================================================================================
  template<typename E, typename Order, concepts::shape Shape>
  constexpr auto make_bundle(Shape const& shp, kwk::config::position_type span)
      -> as_bundle_t<E, Order, Shape>
  {
    static_assert(kumi::concepts::product_type<E>,
                  "make_bundle is product-only : a uniform (scalar) space is the bare fiber "
                  "as_fiber_t<E>");
    using inter_t = typename __::interleaving_of<std::remove_cvref_t<Order>>::type;
    // The per-leaf origin VALUE FORMS (a `constant` for an absorbed origin, a runtime
    // `std::size_t` for a stored one) straight into the bundle's own origins ctor.
    return [ & ]<std::size_t... I>(std::index_sequence<I...>)
    {
      return as_bundle_t<E, Order, Shape> {
          kwk::__::origin<E, I, inter_t, Shape>(shp, static_cast<std::size_t>(span))...};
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
  template<std::size_t I, typename Kind, typename Inter, typename... Fibs>
    requires(I < sizeof...(Fibs))
  struct tuple_element<I, kwk::bundle<Kind, Inter, Fibs...>>
  {
    using type = kumi::element_t<I, kumi::tuple<Fibs...>>;
  };

  template<typename Kind, typename Inter, typename... Fibs>
  struct tuple_size<kwk::bundle<Kind, Inter, Fibs...>>
      : std::integral_constant<std::size_t, sizeof...(Fibs)>
  {
  };
}

//======================================================================================================================
// Bundle record protocol: a bundle whose `Kind` is a labeled kumi *record* is itself a record
// (its fibers take the field labels via `kumi::label_of`).
//======================================================================================================================
namespace kumi
{
  template<typename Kind, typename Inter, typename... Fibs>
    requires(kumi::concepts::record_type<Kind> && sizeof...(Fibs) == kumi::size_v<Kind>)
  inline constexpr bool is_record_type_v<kwk::bundle<Kind, Inter, Fibs...>> = true;
}
