//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once
//======================================================================================================================
/**
  @defgroup topology Topology
  @ingroup utility
  @brief Position and fiber machinery : the fiber and bundle backends.
**/
//======================================================================================================================

#include <kiwaku/utility/topology/fiber.hpp>
#include <kiwaku/utility/topology/bundle.hpp>
#include <kiwaku/utility/topology/trivialization.hpp>

#include <kumi/kumi.hpp>

namespace kwk
{
  //==================================================================================================================
  /**
    @ingroup topology
    @brief The topology of a scalar (uniform) space of kind `Kind` : the bare fiber at origin 0

    Empty and EBO-able (adds no bytes), never a one-fiber bundle.
  **/
  //==================================================================================================================
  template<typename Kind> using as_fiber_t = kwk::fiber<Kind, 0>;

  //==================================================================================================================
  /**
    @ingroup topology
    @brief The topology of a space of kind `Kind` under the storage order `Order` over `Shape`

    Declaration-only dispatch : a product kind is a `bundle`, a scalar kind the bare `fiber`
    at origin 0, so the unselected backend is never formed.
  **/
  //==================================================================================================================
  namespace __
  {
    // The scalar branch : a declaration only, never defined.
    template<typename Kind, typename Order, concepts::shape Shape> as_fiber_t<Kind> as_topology;

    template<typename Kind, typename Order, concepts::shape Shape>
      requires(kumi::concepts::product_type<Kind>)
    as_bundle_t<Kind, Order, Shape> as_topology<Kind, Order, Shape>;
  }

  template<typename Kind, typename Order, concepts::shape Shape>
  using as_topology_t = decltype(__::as_topology<Kind, Order, Shape>);

  //==================================================================================================================
  /**
    @ingroup topology
    @brief The byte size of the region of `Shape` elements of kind `Kind` under `Order`

    The single construction-time sizing fact of the (kind, shape, order) triple, read from the
    trivialization's `region_bytes`.
  **/
  //==================================================================================================================
  template<typename Kind, typename Order, concepts::shape Shape>
  static constexpr std::size_t region_bytes(Shape const&               shp,
                                            kwk::config::position_type span) noexcept
  {
    using inter_t = typename __::interleaving_of<std::remove_cvref_t<Order>>::type;
    return __::region_bytes<Kind, inter_t, Shape>(shp, static_cast<std::size_t>(span));
  }

  //==================================================================================================================
  /**
    @ingroup topology
    @brief The topology of a freshly-built region of `Shape` elements of kind `Kind` under
           `Order`

    The value-level twin of `as_topology_t` : product `bundle` vs uniform bare `fiber` at origin 0.
  **/
  //==================================================================================================================
  template<typename Kind, typename Order, concepts::shape Shape>
  constexpr auto make_topology(Shape const& shp, kwk::config::position_type span)
  {
    if constexpr(kumi::concepts::product_type<Kind>)
      return kwk::make_bundle<Kind, Order, Shape>(shp, span);
    else return as_fiber_t<Kind> {};
  }
}
