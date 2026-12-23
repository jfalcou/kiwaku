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
    // Shape-driven (nested) geometry: the bundle's nested read path.
    // A NESTED shape nests its extents (`shape{4_c, 4_c, shape{2_c, 2_c}}`).
    //================================================================================================================

    // The per-leaf origin VALUE FORM (a `constant<V>` for an absorbed origin, a runtime
    // `std::size_t` for a stored one) is the trivialization's `origin<Record, J>`.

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
    // bundle*: a tuple/record of references nested to match `Kind`'s own nesting.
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

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_layout
      @brief Nests a flat tuple of references to leaves as a record is nested

      No object stores an element of a record collection. A read computes a reference to each
      leaf, and the function groups these references as the record groups its fields. The result
      is the element that a [bundle's](@ref kwk_dev_record_bundle) `operator()` returns. For a
      source that has a list or a pointer per field, the builder also calls the function to read
      an element.

      @tparam Parent the record, a tuple or a labeled record.
      @tparam Base the index in `refs` of the record's first leaf.
      @param refs the references to the leaves, depth first.
      @return a `kumi::record` for a labeled record and a `kumi::tuple` otherwise, with a
              reference per leaf. A record nested in `Parent` gives a nested result of the
              same form.

      ## Example:
      @snippet{trimleft} doc/developer/layout_internals.cpp build_nested
    **/
    //==================================================================================================================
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
    template<typename E, typename Order, typename Shape, typename Stride, typename Is>
    struct as_bundle_of;
    template<typename E, typename Order, typename Shape, typename Stride, std::size_t... I>
    struct as_bundle_of<E, Order, Shape, Stride, std::index_sequence<I...>>
    {
      static_assert(kumi::concepts::product_type<E>,
                    "as_bundle_t is product-only : a uniform (scalar) kind is the bare fiber "
                    "as_fiber_t<E>, not a bundle");
      // The arrangement the bundle paces under : the order's interleaving, which gives the block
      // levels. The per-leaf read (`get<J>`) uses the levels and the kind.
      using inter_t = typename __::interleaving_of<std::remove_cvref_t<Order>>::type;
      using levels_t =
          decltype(make_levels<E, inter_t>(std::declval<Shape>(), std::declval<Stride>()));
      using type =
          bundle_t<E,
                   inter_t,
                   __::fiber_t<kumi::element_t<I, leaves_t<E>>,
                               as_dimension_v<decltype(origin<E, I>(std::declval<levels_t>(),
                                                                    std::size_t {0}))>>...>;
    };

    //==================================================================================================================
    /**
      @ingroup topology
      @brief The topology of a record: one fiber per leaf, under an interleaving

      A bundle has a [fiber](@ref kwk_dev_record_fiber) for each leaf of the record `Kind`, in the
      order of `kwk::leaves_t<Kind>`. Each fiber stores the starting byte of its leaf's values.

      The class inherits from `kumi::tuple<Fibers...>` and has no other data member. Its `sizeof`
      is therefore 1 when every origin is static, and `sizeof(std::size_t)` times the number of
      run-time origins otherwise. Through this base, the bundle follows the tuple protocol with an
      element per fiber, and the free function `kwk::get<I>` returns the fiber `I`.

      Each read receives the collection's `region_t`, which has the block levels, and computes the
      byte step between two elements from these levels.

      `kwk::bundle` is the class's public name.

      A `Kind` that is not a product type fails a `static_assert`.

      `kumi::is_record_type_v` is true for a bundle whose kind is a labeled record with as many
      fields as leaves.

      A bundle can be passed to a factory without an identifier, as the option that
      `kwk::topology` identifies.

      @tparam Kind the record.
      @tparam Interleaving the storage order's member type `interleaving`: `kwk::aos`,
              `kwk::soa`, or `kwk::aosoa`.
      @tparam Fibers a `fiber_t` per leaf, in the order of `kwk::leaves_t<Kind>`.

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
        @brief The fiber tuple that the bundle inherits from
      **/
      //================================================================================================================
      using fibers_type  = kumi::tuple<Fibers...>;

      // The interleaving this bundle paces under : the self-description the interleaving trait
      // reads.
      using interleaving = Interleaving;

      // The bundle is a trivial value : default the copy/move. These explicit copy/move
      // declarations keep a copy of the bundle from ever being routed through the origins ctor.
      constexpr bundle_t() noexcept
          : fibers_type()
      {
      }
      constexpr bundle_t(bundle_t const&) noexcept            = default;
      constexpr bundle_t(bundle_t&&) noexcept                 = default;
      constexpr bundle_t& operator=(bundle_t const&) noexcept = default;
      constexpr bundle_t& operator=(bundle_t&&) noexcept      = default;

      //================================================================================================================
      /**
        @brief Constructs a bundle from one origin per fiber

        Each origin is a `kwk::constant` or a number of bytes, as `kwk::__::origin` returns it. The
        fiber's constructor converts it.

        @tparam Offs the origin types.
        @param offs the origins, one per leaf.
      **/
      //================================================================================================================
      template<typename... Offs>
        requires(sizeof...(Offs) == sizeof...(Fibers) &&
                 (... && !std::is_same_v<std::remove_cvref_t<Offs>, bundle_t>))
      explicit constexpr bundle_t(Offs&&... offs) noexcept(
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
        @brief The origin of the leaf `I`, in bytes after the base pointer

        @tparam I the index of the leaf in `kwk::leaves_t<Kind>`.
        @return the origin that the fiber `I` stores.
      **/
      //================================================================================================================
      template<std::size_t I> constexpr std::size_t offset() const noexcept
      {
        return kumi::get<I>(static_cast<fibers_type const&>(*this)).offset();
      }

      //================================================================================================================
      /**
        @brief Computes the tuple of the pointers `base + offset<I>()`, one per leaf

        @tparam Self the bundle type.
        @tparam Base the type that `base` points to.
        @param base the collection's base pointer.
        @return a `kumi::tuple` of pointers.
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
        @brief Returns the references to every leaf of one element

        @param base the collection's base pointer.
        @param region the collection's region.
        @param at the element's slot, or its coordinates and the stride, as `get<J>` takes
                  them.
        @return the `kumi::tuple` of the references that `get<J>` returns, in the order of
                `kwk::leaves_t<Kind>`.
      **/
      //================================================================================================================
      template<typename Self, typename Base, typename Region, typename... At>
      [[nodiscard]] constexpr auto
      leaf_refs(this Self& self, Base* base, Region const& region, At const&... at) noexcept
      {
        return [ & ]<std::size_t... J>(std::index_sequence<J...>)
        {
          return kumi::tuple<decltype(self.template get<J>(base, region, at...))...> {
              self.template get<J>(base, region, at...)...};
        }(std::make_index_sequence<sizeof...(Fibers)> {});
      }

      //================================================================================================================
      /**
        @brief Returns one element, as references to its leaves nested as `Kind`

        The function passes the result of `leaf_refs` to `kwk::__::build_nested`. An assignment to
        a leaf of the result writes into the region, and every reference is `const` when `base`
        points to a `const` type.

        @param base the collection's base pointer.
        @param region the collection's region.
        @param at the element's slot, or its coordinates and the stride, as `get<J>` takes
                  them.
        @return a `kumi::record` for a labeled record and a `kumi::tuple` otherwise.
      **/
      //================================================================================================================
      template<typename Self, typename Base, typename Region, typename... At>
      constexpr decltype(auto)
      operator()(this Self& self, Base* base, Region const& region, At const&... at) noexcept
      {
        return kwk::__::build_nested<Kind, 0>(self.leaf_refs(base, region, at...));
      }

      //================================================================================================================
      /**
        @brief Returns a reference to the leaf `J` of an element

        The leaf is at the byte \f$\mathrm{base} + \mathrm{origin} + \mathrm{step}\f$, where the
        origin is stored by the fiber `J` and the step is the
        [byte step](@ref kwk_dev_record_trivialization) that `region.step<Kind, J>(at...)` returns.
        The reference is resolved by the fiber `J`.

        @tparam J the leaf's index in `kwk::leaves_t<Kind>`.
        @param base the collection's base pointer.
        @param region the collection's region.
        @param at a flat slot of the region, or the element's 0-based coordinates followed by
               each axis's element stride.
        @return a reference to the leaf's element at `at`.
      **/
      //================================================================================================================
      template<std::size_t J, typename Self, typename Base, typename Region, typename... At>
      constexpr decltype(auto)
      get(this Self& self, Base* base, Region const& region, At const&... at) noexcept
      {
        return kumi::get<J>(static_cast<fibers_type const&>(self))
            .resolve(base, region.template step<Kind, J>(at...));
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
    @brief The public name of the record topology `kwk::__::bundle_t`

    @tparam Kind the record.
    @tparam Interleaving `kwk::aos`, `kwk::soa`, or `kwk::aosoa`.
    @tparam Fibers one fiber per leaf, in the order of `kwk::leaves_t<Kind>`.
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
    @brief Returns the fiber of leaf `I` in a bundle

    Argument-dependent lookup finds the function for `get<I>(c->topology())` over a collection
    `c` of records.

    @tparam I the index of the leaf in `kwk::leaves_t<Kind>`.
    @tparam Kind the record.
    @tparam Inter the interleaving.
    @tparam Fibs the fibers of the bundle.
    @param b the bundle.
    @return the fiber `I` of `b`.
  **/
  //==================================================================================================================
  template<std::size_t I, typename Kind, typename Inter, typename... Fibs>
  constexpr decltype(auto) get(bundle<Kind, Inter, Fibs...> const& b) noexcept
  {
    return kumi::get<I>(static_cast<kumi::tuple<Fibs...> const&>(b));
  }

  template<std::size_t I, typename Kind, typename Inter, typename... Fibs>
  constexpr decltype(auto) get(bundle<Kind, Inter, Fibs...>& b) noexcept
  {
    return kumi::get<I>(static_cast<kumi::tuple<Fibs...>&>(b));
  }

  //==================================================================================================================
  /**
    @ingroup topology
    @brief The bundle type of a record over a shape under a storage order

    `make_bundle` returns a value of this type. A leaf's fiber has the origin that
    `kwk::__::origin` returns. That origin is static when every block level of the region is a
    constant.

    @tparam E the record.
    @tparam Order the storage order option type.
    @tparam Shape the shape of the region.
    @tparam Stride the stride of the region, the canonical one of `Shape` under `Order` by default.
  **/
  //==================================================================================================================
  template<typename E,
           typename Order,
           concepts::shape Shape,
           typename Stride = decltype(kwk::to_stride(std::declval<Shape>(), std::declval<Order>()))>
  using as_bundle_t = typename __::
      as_bundle_of<E, Order, Shape, Stride, std::make_index_sequence<__::leaf_count_v<E>>>::type;

  //==================================================================================================================
  /**
    @ingroup topology
    @brief Computes the bundle of a record over a shape and a stride

    The function computes the block levels with `kwk::__::make_levels`, then the origin of each
    leaf with `kwk::__::origin`, which reads the cosize of the stride over the shape when the
    region has no block level. `kwk::make_topology` calls it for a record.

    @tparam E the record.
    @tparam Order the storage order option type.
    @param shp the shape of the region.
    @param stride the stride of the region.
    @return the `bundle` topology of the region.
  **/
  //==================================================================================================================
  template<typename E, typename Order, concepts::shape Shape, typename Stride>
  constexpr auto make_bundle(Shape const& shp, Stride const& stride)
      -> as_bundle_t<E, Order, Shape, Stride>
  {
    static_assert(kumi::concepts::product_type<E>,
                  "make_bundle is product-only : a uniform (scalar) space is the bare fiber "
                  "as_fiber_t<E>");
    using inter_t     = typename __::interleaving_of<std::remove_cvref_t<Order>>::type;
    // The per-leaf origin VALUE FORMS (a `constant` for an absorbed origin, a runtime
    // `std::size_t` for a stored one) straight into the bundle's own origins ctor.
    auto const levels = kwk::__::make_levels<E, inter_t>(shp, stride);
    auto const span   = static_cast<std::size_t>(stride.cosize(shp));
    return [ & ]<std::size_t... I>(std::index_sequence<I...>)
    {
      return as_bundle_t<E, Order, Shape, Stride> {kwk::__::origin<E, I>(levels, span)...};
    }(std::make_index_sequence<__::leaf_count_v<E>> {});
  }
}

//======================================================================================================================
/* Tuple protocol : a bundle is a product of its per-field fibers, one `fiber` per flattened leaf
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
