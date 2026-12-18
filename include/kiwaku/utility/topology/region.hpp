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
    @brief The storage of the block levels of a region

    Levels that are all compile-time constants take no storage. A stored level is 1 by default.

    @tparam Levels the block levels of the region, innermost first.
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
    @brief The storage of the extents of a region

    Extents that are all compile-time constants, and the empty tuple of a region without a curve,
    take no storage.

    @tparam Extents the shape a curve covers, an empty tuple without a curve.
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
    @brief The description of the base space of a collection

    The base space is the memory a table lays out. A region of records has its block levels, the
    numbers of elements at which the fields alternate, and a view over a collection of records has
    the region of that collection, whatever its own shape and strides. The region of a slice of a
    collection read along a space-filling curve has the extents of the table the curve covers.

    @tparam Levels the block levels of the region, innermost first.
    @tparam Extents the shape a curve covers, an empty tuple without a curve.
  **/
  //====================================================================================================================
  template<typename Levels = compressed_tuple<>, typename Extents = kumi::tuple<>>
  struct KIWAKU_STRUCT_ABI region_t
      : level_storage<Levels>
      , extent_storage<Extents>
  {
    using element_type   = region_t;
    //! @brief The type of the block levels of the region
    using levels_type    = Levels;
    //! @brief The type of the extents of the region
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
      @brief The number of bytes between the first leaf `J` of the region and the one at a point

      @tparam Record the record of the region.
      @tparam J the index of the flattened leaf.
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
    @brief Whether the byte step of a leaf is proportional to the flat slot of a region

    A region is linear without a block level, or with the single block level 1 known at compile
    time. A type that is not a region is linear.

    @tparam Region the type of a region, or of another component of a collection.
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

  //! @ingroup kiwaku_developer_space
  //! @brief Whether a collection has a linear region or no region
  template<typename Col>
  inline constexpr bool linear_region_v = []
  {
    if constexpr(requires(Col const& c) { c->region(); })
      return linear_v<std::remove_cvref_t<decltype(std::declval<Col const&>()->region())>>;
    else return true;
  }();

  //! @ingroup kiwaku_developer_space
  //! @brief Converts a value to a coordinate of a placement, a `kwk::constant` when the value is a
  //!        compile-time constant
  template<typename T> constexpr auto as_coordinate(T const& v) noexcept
  {
    if constexpr(concepts::static_constant<T>)
      return kwk::constant<static_cast<std::ptrdiff_t>(T::value)> {};
    else return static_cast<kwk::config::position_type>(v);
  }

  //! @ingroup kiwaku_developer_space
  //! @brief Adds two coordinates of a placement, to a `kwk::constant` when both are compile-time
  //!        constants
  template<typename A, typename B> constexpr auto coordinate_sum(A const& a, B const& b) noexcept
  {
    if constexpr(concepts::static_constant<A> && concepts::static_constant<B>) return a + b;
    else
      return static_cast<kwk::config::position_type>(a) +
             static_cast<kwk::config::position_type>(b);
  }

  //! @ingroup kiwaku_developer_space
  //! @brief Multiplies two coordinates of a placement, to a `kwk::constant` when both are
  //!        compile-time constants
  template<typename A, typename B>
  constexpr auto coordinate_product(A const& a, B const& b) noexcept
  {
    if constexpr(concepts::static_constant<A> && concepts::static_constant<B>) return a * b;
    else
      return static_cast<kwk::config::position_type>(a) *
             static_cast<kwk::config::position_type>(b);
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_space
    @brief Builds a placement from the start and the step of each flat axis

    @param starts the global coordinates of the first element of the view, one per flat axis.
    @param steps the numbers of global positions between two neighbors of the view, one per flat
           axis.
    @return the placement, each coordinate converted by `as_coordinate`.
  **/
  //====================================================================================================================
  template<typename... Starts, typename... Steps>
  constexpr auto make_placement(kumi::tuple<Starts...> const& starts,
                                kumi::tuple<Steps...> const&  steps) noexcept;

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_space
    @brief The place of a view in the global space of a curve

    The global coordinates of the first element of the view, and the number of global positions
    between two neighbors of the view along each axis. A coordinate known at compile time is a
    `kwk::constant` and takes no storage.

    @tparam Coords the start of each flat axis, then the step of each flat axis.
  **/
  //====================================================================================================================
  template<typename... Coords> struct placement_t : private compressed_tuple<Coords...>
  {
    using element_type                            = placement_t;
    using storage_type                            = compressed_tuple<Coords...>;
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

    //! @brief The global coordinate of the first element of the view along the flat axis `I`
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
      @brief Computes the global coordinates of a position of the view

      \f$g_i = \mathrm{start}_i + p_i \, \mathrm{step}_i\f$ along each flat axis \f$i\f$.

      @param at the 0-based coordinates \f$p_i\f$ of an element of the view.
      @return the global coordinates, one `kwk::config::position_type` per flat axis.
    **/
    //==================================================================================================================
    template<kumi::concepts::product_type Position>
    [[nodiscard]] constexpr auto global(Position const& at) const noexcept
    {
      using coordinate_t = kwk::config::position_type;
      auto const flat    = kumi::flatten_all(at);
      return [ & ]<std::size_t... I>(std::index_sequence<I...>)
      {
        return kumi::tuple {
            (static_cast<coordinate_t>(start<I>()) + static_cast<coordinate_t>(kumi::get<I>(flat)) *
                                                         static_cast<coordinate_t>(step<I>()))...};
      }(std::make_index_sequence<coordinate_count> {});
    }

    //==================================================================================================================
    /**
      @brief Computes the placement of a slice of the view

      Along each flat axis, the start of the slice is multiplied by the step of the view and added
      to the start of the view, and the two steps are multiplied.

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

  //! @ingroup kiwaku_developer_space
  //! @brief Identifier of the option that names the region of a collection
  struct region_id : kumi::identifier<region_id>
  {
    template<typename Levels, typename Extents>
    constexpr auto operator=(region_t<Levels, Extents> const& r) const noexcept
    {
      return kumi::field<region_id, region_t<Levels, Extents>> {r};
    }

    friend constexpr auto to_str(region_id) { return kwk::str {"Region"}; }
  };

  //! @ingroup kiwaku_developer_space
  //! @brief Identifier of the option that names the placement of a view
  struct placement_id : kumi::identifier<placement_id>
  {
    template<typename... Coords>
    constexpr auto operator=(placement_t<Coords...> const& p) const noexcept
    {
      return kumi::field<placement_id, placement_t<Coords...>> {p};
    }

    friend constexpr auto to_str(placement_id) { return kwk::str {"Placement"}; }
  };

  //! @ingroup kiwaku_developer_space
  //! @brief Option naming the region of the source of a view
  inline constexpr region_id    of_region {};
  //! @ingroup kiwaku_developer_space
  //! @brief Option naming the placement of a view in the global space of a curve
  inline constexpr placement_id placed {};
}
