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
#include <kiwaku/concepts/value.hpp>
#include <kiwaku/detail/compressed_tuple.hpp>
#include <kiwaku/detail/identifiers.hpp>
#include <kiwaku/detail/self_property.hpp>
#include <kiwaku/utility/numeric/fixed.hpp>
#include <kiwaku/utility/topology/trivialization.hpp>

#include <kumi/kumi.hpp>

#include <cstddef>
#include <type_traits>
#include <utility>

namespace kwk::__
{
  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_space
    @brief Storage of a region's block levels

    `region_t` inherits the member `levels()` from this class. `Levels` is the `compressed_tuple`
    that `make_levels` computes for a collection of records, with one element per
    [block level](@ref kwk_dev_base_space_levels). Levels that are all compile-time constants take
    no storage, and neither does the empty tuple of a region without a level. A stored level is 1
    by default.

    @tparam Levels the block levels of the region, innermost first.

    ## Example:
    @snippet{trimleft} doc/developer/region_internals.cpp level_storage
  **/
  //====================================================================================================================
  template<typename Levels> struct level_storage
  {
  private:
    Levels values;

  public:
    constexpr level_storage() noexcept
        : values([]<std::size_t... L>(std::index_sequence<L...>)
                 { return Levels {((void)L, kwk::config::size_type {1})...}; }(
                     std::make_index_sequence<kumi::size_v<Levels>> {}))
    {
    }
    constexpr level_storage(Levels const& l) noexcept
        : values(l)
    {
    }

    //! @brief The block levels of the region, innermost first
    [[nodiscard]] constexpr Levels const& levels() const noexcept { return values; }
  };

  template<typename Levels>
    requires(std::is_empty_v<Levels>)
  struct level_storage<Levels>
  {
    constexpr level_storage() = default;
    constexpr level_storage(Levels const&) noexcept {}

    //! @brief The block levels of the region, innermost first
    [[nodiscard]] static constexpr Levels levels() noexcept { return {}; }
  };

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_space
    @brief Storage of a region's extents

    `region_t` inherits the member `extents()` from this class. When the region belongs to a
    collection slice read along a [curve](@ref kwk_dev_base_space_curve), `Extents` is the shape
    type of the table that the curve covers. Each read of the slice gives these extents to the
    curve. Extents that are all compile-time constants, and the empty tuple of a region without a
    curve, take no storage.

    @tparam Extents the shape a curve covers, an empty tuple without a curve.

    ## Example:
    @snippet{trimleft} doc/developer/region_internals.cpp extent_storage
  **/
  //====================================================================================================================
  template<typename Extents> struct extent_storage
  {
  private:
    Extents values;

  public:
    constexpr extent_storage() = default;
    constexpr extent_storage(Extents const& e) noexcept
        : values(e)
    {
    }

    //! @brief The shape of the table that a curve covers, an empty tuple without a curve
    [[nodiscard]] constexpr Extents const& extents() const noexcept { return values; }
  };

  template<typename Extents>
    requires(std::is_empty_v<Extents>)
  struct extent_storage<Extents>
  {
    constexpr extent_storage() = default;
    constexpr extent_storage(Extents const&) noexcept {}

    //! @brief The shape of the table that a curve covers, an empty tuple without a curve
    [[nodiscard]] static constexpr Extents extents() noexcept { return {}; }
  };

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_space
    @brief Description of a collection's [base space](@ref kwk_dev_base_space)

    For records, a region has block levels, which count the elements after which fields alternate.
    A view over records copies the region from its source, whatever its own shape and strides.

    For a slice read along a space-filling curve, a region has the extents of the table that the
    curve covers. Scalar collections built over no such slice have no region.

    When the builder runs, `region_part` puts the region in the pack, after the storage, and
    `c->region()` returns it. When a record is read, the [bundle](@ref kwk_dev_record_bundle)
    receives the region and calls `step` to compute the byte step for each field.

    @tparam Levels the block levels of the region, innermost first.
    @tparam Extents the shape a curve covers, an empty tuple without a curve.

    ## Example:
    @snippet{trimleft} doc/developer/region_internals.cpp region_t
  **/
  //====================================================================================================================
  template<typename Levels = compressed_tuple<>, typename Extents = kumi::tuple<>>
  struct KIWAKU_STRUCT_ABI region_t
      : level_storage<Levels>
      , extent_storage<Extents>
  {
    using element_type   = region_t;
    //! @brief The type of the region's block levels
    using levels_type    = Levels;
    //! @brief The type of the region's extents
    using extents_type   = Extents;

    constexpr region_t() = default;
    constexpr region_t(Levels const& l, Extents const& e) noexcept
        : level_storage<Levels>(l)
        , extent_storage<Extents>(e)
    {
    }

    using level_storage<Levels>::levels;
    using extent_storage<Extents>::extents;

    //! @brief Returns the region itself, with the constness and the value category of the object
    //!        it is called on
    template<typename Self> [[nodiscard]] constexpr decltype(auto) region(this Self&& self) noexcept
    {
      using self_t = __::copy_cvref_t<Self, region_t>;
      return kwk::__::forward_like<Self>(static_cast<self_t&>(self));
    }

    //==================================================================================================================
    /**
      @brief The number of bytes from the first value of leaf `J` to its value at a point

      The function returns `kwk::__::step<Record, J>(levels(), at...)`. A single argument is a
      slot, and two arguments are a position and the element strides of its axes.

      @tparam Record the record of the region.
      @tparam J the index of the leaf in `kwk::leaves_t<Record>`.
      @param at a flat slot of the region, or the 0-based coordinates of an element followed by the
             element stride of each axis.
      @return the byte step of the leaf.
    **/
    //==================================================================================================================
    template<typename Record, std::size_t J, typename... At>
      requires(sizeof...(At) == 1 || sizeof...(At) == 2)
    [[nodiscard]] constexpr std::size_t step(At const&... at) const noexcept
    {
      return kwk::__::step<Record, J>(levels(), at...);
    }
  };

  template<typename Levels, typename Extents>
  region_t(Levels const&, Extents const&) -> region_t<Levels, Extents>;

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_space
    @brief Whether the type of a region makes the byte step of every leaf proportional to the slot

    A region is linear without a block level, or with the single block level 1 known at compile
    time. The trait is false for any other type of region, including a region that stores a level
    equal to 1. A type that is not a region is linear, and `collection` evaluates the trait over
    every component of its [pack](@ref kwk_dev_collection_pack).

    When the trait is false for its region, a collection without a
    [parametric sink](@ref kwk_dev_accessor_parametric) computes the byte step of each field axis
    by axis, from the coordinates of the element. Its slices and
    [partial indexes](@ref kwk_dev_collection_partial) are not `noexcept`, since the builder checks
    `keeps_levels` on them with `KIWAKU_ASSUME`, which can be defined to throw.

    @tparam Region the type of a region, or of another component of a collection.

    ## Example:
    @snippet{trimleft} doc/developer/region_internals.cpp linear_v
  **/
  //====================================================================================================================
  template<typename Region> inline constexpr bool linear_v = true;
  template<typename Levels, typename Extents>
  inline constexpr bool linear_v<region_t<Levels, Extents>> = []
  {
    if constexpr(kumi::size_v<Levels> == 0) return true;
    else if constexpr(kumi::size_v<Levels> == 1 && std::is_empty_v<Levels>)
      return get<0>(Levels {}) == 1;
    else return false;
  }();

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_space
    @brief Whether a collection has a linear region or no region

    The trait is `linear_v` of the type that `c->region()` returns, and true for a collection
    without that member. The builder reads it for a view over a collection. When it is false,
    `check_window` checks that the view keeps the
    [block levels of the source](@ref kwk_dev_base_space_views), and `rebased_product_bundle`
    computes each leaf's byte step from the source's first slot to the slot at the offset.

    @tparam Col the collection type.

    ## Example:
    @snippet{trimleft} doc/developer/region_internals.cpp linear_region_v
  **/
  //====================================================================================================================
  template<typename Col>
  inline constexpr bool linear_region_v = []
  {
    if constexpr(requires(Col const& c) { c->region(); })
      return linear_v<std::remove_cvref_t<decltype(std::declval<Col const&>()->region())>>;
    else return true;
  }();

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_space
    @brief Converts a value to a placement coordinate, a `kwk::constant` when the value is a
           compile-time constant

    A [placement](@ref kwk_dev_base_space_placement) coordinate is the start or the step of a view
    along one axis. A compile-time constant gives a `kwk::constant` of its value converted to
    `kwk::config::index_type`. That `kwk::constant` takes no storage in the placement. Any other
    value is converted to `kwk::config::index_type`, and a negative step keeps its sign in both
    cases. `make_placement` calls the function on each start and each step.

    @param v the value, an integer or a compile-time constant.
    @return the coordinate.

    ## Example:
    @snippet{trimleft} doc/developer/region_internals.cpp as_coordinate
  **/
  //====================================================================================================================
  template<typename T> constexpr auto as_coordinate(T const& v) noexcept
  {
    if constexpr(concepts::static_constant<T>)
      return kwk::constant<static_cast<kwk::config::index_type>(T::value)> {};
    else return static_cast<kwk::config::index_type>(v);
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_space
    @brief Returns the sum of two placement coordinates, a `kwk::constant` when both are
           compile-time constants

    `placement_t::then` calls the function to add the start of a view to the scaled start of a
    slice. The sum of two `kwk::constant` objects is a `kwk::constant`, which takes no storage in
    the composed placement. Any other pair is added as two values of `kwk::config::index_type`.

    @param a the first coordinate.
    @param b the second coordinate.
    @return the sum of the two coordinates.

    ## Example:
    @snippet{trimleft} doc/developer/region_internals.cpp coordinate_sum
  **/
  //====================================================================================================================
  template<typename A, typename B> constexpr auto coordinate_sum(A const& a, B const& b) noexcept
  {
    if constexpr(concepts::static_constant<A> && concepts::static_constant<B>) return a + b;
    else return static_cast<kwk::config::index_type>(a) + static_cast<kwk::config::index_type>(b);
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_space
    @brief Returns the product of two placement coordinates, a `kwk::constant` when both are
           compile-time constants

    `placement_t::then` calls the function to scale the start of a slice by the step of a view,
    and to multiply the step of the view by the step of the slice. The product of two
    `kwk::constant` objects is a `kwk::constant`, which takes no storage in the composed
    placement. Any other pair is multiplied as two values of `kwk::config::index_type`.

    @param a the first coordinate.
    @param b the second coordinate.
    @return the product of the two coordinates.

    ## Example:
    @snippet{trimleft} doc/developer/region_internals.cpp coordinate_product
  **/
  //====================================================================================================================
  template<typename A, typename B>
  constexpr auto coordinate_product(A const& a, B const& b) noexcept
  {
    if constexpr(concepts::static_constant<A> && concepts::static_constant<B>) return a * b;
    else return static_cast<kwk::config::index_type>(a) * static_cast<kwk::config::index_type>(b);
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_space
    @brief Builds a placement from the start and the step of each flat axis

    When a collection read along a curve is sliced, its member `placed_view` calls the function
    with the position where the slice starts and the step of each slicer. `placement_t::then`
    calls it with the coordinates of a composed placement.

    @param starts the global coordinates of the view's first element, one per flat axis.
    @param steps the numbers of global positions between two neighbors of the view, one per flat
           axis.
    @return the placement, each coordinate converted by `as_coordinate`.

    ## Example:
    @snippet{trimleft} doc/developer/region_internals.cpp make_placement
  **/
  //====================================================================================================================
  template<typename... Starts, typename... Steps>
  constexpr auto make_placement(kumi::tuple<Starts...> const& starts,
                                kumi::tuple<Steps...> const&  steps) noexcept;

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_space
    @brief The place of a view in the global space of a curve

    A placement has the global coordinates of the view's first element, and the number of global
    positions between two neighbors of the view along each axis. A coordinate known at compile
    time is a `kwk::constant` and takes no storage.

    A slice read along a [curve](@ref kwk_dev_base_space_curve) has a placement in its pack.
    `c->placement()` returns that placement. Each read calls `global` on the element's coordinates
    in the slice, then passes the result and the region's extents to the curve.

    @tparam Coords the start of each flat axis, then the step of each flat axis.

    ## Example:
    @snippet{trimleft} doc/developer/region_internals.cpp placement_t
  **/
  //====================================================================================================================
  template<typename... Coords> struct placement_t : private compressed_tuple<Coords...>
  {
    using element_type                            = placement_t;
    using storage_type                            = compressed_tuple<Coords...>;
    //! @brief The number of flat axes of the view, half the number of coordinates
    static constexpr std::size_t coordinate_count = sizeof...(Coords) / 2;

    constexpr placement_t()                       = default;
    constexpr placement_t(Coords const&... c) noexcept
        : storage_type {c...}
    {
    }

    //! @brief Returns the placement itself, with the constness and the value category of the
    //!        object it is called on
    template<typename Self>
    [[nodiscard]] constexpr decltype(auto) placement(this Self&& self) noexcept
    {
      using self_t = __::copy_cvref_t<Self, placement_t>;
      return kwk::__::forward_like<Self>(static_cast<self_t&>(self));
    }

    //! @brief The global coordinate of the view's first element along the flat axis `I`
    template<std::size_t I> [[nodiscard]] constexpr auto start() const noexcept
    {
      return get<I>(static_cast<storage_type const&>(*this));
    }

    //! @brief The number of global positions between two neighbors of the view along the flat axis
    //!        `I`
    template<std::size_t I> [[nodiscard]] constexpr auto step() const noexcept
    {
      return get<coordinate_count + I>(static_cast<storage_type const&>(*this));
    }

    //==================================================================================================================
    /**
      @brief Computes the global coordinates of a view position

      Each global coordinate is the start of its axis plus the coordinate in `at` times the step
      of its axis.

      The function computes in `kwk::config::index_type`, so a negative step gives a smaller
      coordinate. Each global coordinate lies in the table, and the function converts it to
      `kwk::config::position_type`.

      @param at the 0-based coordinates of an element in the view.
      @return the global coordinates, a `kwk::config::position_type` per flat axis.
    **/
    //==================================================================================================================
    template<kumi::concepts::product_type Position>
    [[nodiscard]] constexpr auto global(Position const& at) const noexcept
    {
      using coordinate_t = kwk::config::index_type;
      using position_t   = kwk::config::position_type;
      auto const flat    = kumi::flatten_all(at);
      return [ & ]<std::size_t... I>(std::index_sequence<I...>)
      {
        return kumi::tuple {static_cast<position_t>(static_cast<coordinate_t>(start<I>()) +
                                                    static_cast<coordinate_t>(kumi::get<I>(flat)) *
                                                        static_cast<coordinate_t>(step<I>()))...};
      }(std::make_index_sequence<coordinate_count> {});
    }

    //==================================================================================================================
    /**
      @brief Computes the placement of a view slice in the global space

      Along each axis, the new start is the view's start plus the product of the slice's start
      and the view's step. The new step is the product of both steps.

      The result's `global` map is the composition of the view's `global` map and the slice's
      `global` map. For any coordinates, its `global` equals the `global` of the view, taken at
      the `global` of the slice.

      A start or a step of the result is a `kwk::constant` when every value used to compute it is a
      `kwk::constant`.

      @param slice the placement of the slice in the view.
      @return the placement of the slice in the global space.
    **/
    //==================================================================================================================
    template<typename... Others>
    [[nodiscard]] constexpr auto then(placement_t<Others...> const& slice) const noexcept
    {
      return [ & ]<std::size_t... I>(std::index_sequence<I...>)
      {
        return make_placement(
            kumi::tuple {coordinate_sum(
                start<I>(), coordinate_product(slice.template start<I>(), step<I>()))...},
            kumi::tuple {coordinate_product(step<I>(), slice.template step<I>())...});
      }(std::make_index_sequence<coordinate_count> {});
    }
  };

  template<typename... Starts, typename... Steps>
  constexpr auto make_placement(kumi::tuple<Starts...> const& starts,
                                kumi::tuple<Steps...> const&  steps) noexcept
  {
    return [ & ]<std::size_t... I>(std::index_sequence<I...>)
    {
      return placement_t {as_coordinate(kumi::get<I>(starts))...,
                          as_coordinate(kumi::get<I>(steps))...};
    }(std::index_sequence_for<Starts...> {});
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_space
    @brief Identifier of the option that names the region of a collection

    The identifier's `operator=` takes a `region_t` and returns the `kumi::field` that pairs the
    region with the identifier. That field is an [option](@ref kwk_dev_builder_options) of the
    builder.

    `to_str` returns the option label `"Region"`. The constant `of_region` is the instance of
    `region_id`.

    ## Example:
    @snippet{trimleft} doc/developer/region_internals.cpp region_id
  **/
  //====================================================================================================================
  struct region_id : kumi::identifier<region_id>
  {
    template<typename Levels, typename Extents>
    constexpr auto operator=(region_t<Levels, Extents> const& r) const noexcept
    {
      return kumi::field<region_id, region_t<Levels, Extents>> {r};
    }

    friend constexpr auto to_str(region_id) { return kwk::str {"Region"}; }
  };

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_space
    @brief Identifier of the option that names the placement of a view

    The identifier's `operator=` takes a `placement_t` and returns the `kumi::field` that pairs the
    placement with the identifier. That field is an [option](@ref kwk_dev_builder_options) of the
    builder.

    `to_str` returns the option label `"Placement"`. The constant `placed` is the instance of
    `placement_id`.

    ## Example:
    @snippet{trimleft} doc/developer/region_internals.cpp placement_id
  **/
  //====================================================================================================================
  struct placement_id : kumi::identifier<placement_id>
  {
    template<typename... Coords>
    constexpr auto operator=(placement_t<Coords...> const& p) const noexcept
    {
      return kumi::field<placement_id, placement_t<Coords...>> {p};
    }

    friend constexpr auto to_str(placement_id) { return kwk::str {"Placement"}; }
  };

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_space
    @brief Option naming the region of a view's source

    The builder function `carried_space` adds `of_region = source->region()` to the options of a
    view over a collection that has a region. When a table read along a curve is sliced, the slice
    takes the option with a region whose extents are the table's shape.

    `region_part` puts the option's region in the pack. For a record collection built without the
    option, `region_part` computes the region.

    ## Example:
    @snippet{trimleft} doc/developer/region_internals.cpp of_region
  **/
  //====================================================================================================================
  inline constexpr region_id    of_region {};

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_space
    @brief Option naming the placement of a view in the global space of a curve

    The slice of a collection read along a curve gives its placement to the builder through this
    option. When a view over such a slice is built without the option, `carried_space` adds the
    slice's placement to the view's options.

    The option places the view in the table that the curve covers, and replaces the placement of
    the source. The builder function `placement_part` puts the placement in the pack, after the
    accessor.

    A collection built without the option has no placement.

    ## Example:
    @snippet{trimleft} doc/developer/region_internals.cpp placed
  **/
  //====================================================================================================================
  inline constexpr placement_id placed {};
}
