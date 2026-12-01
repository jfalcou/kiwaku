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

  Two backends : `fiber` for a scalar / single-leaf space, `bundle` for a product space, with
  the product / scalar dispatch between them.
**/
//======================================================================================================================

#include <kiwaku/utility/topology/fiber.hpp>
#include <kiwaku/utility/topology/bundle.hpp>

#include <kumi/kumi.hpp>

namespace kwk
{
  //==================================================================================================================
  /**
    @ingroup topology
    @brief The topology of a scalar (uniform) space of kind `Kind` : the bare fiber at origin 0

    A scalar space is the bare `fiber` at origin 0 : empty and EBO-able (adds no bytes), never
    a one-fiber bundle.
  **/
  //==================================================================================================================
  template<typename Kind> using as_fiber_t = kwk::fiber_t<Kind, 0>;

  //==================================================================================================================
  /**
    @ingroup topology
    @brief The topology of a space of kind `Kind` under the storage order `Order` over `Shape`

    The single product / scalar dispatch : a product kind is a `bundle`, a scalar kind the bare
    `fiber` at origin 0 ; declaration-only, so the other backend is never formed.
  **/
  //==================================================================================================================
  namespace __
  {
    // The scalar branch : a declaration only, never defined.
    template<typename Kind, typename Order, concepts::shape Shape> as_fiber_t<Kind> as_topology;

    // The product branch : naming `as_topology<...>` for a product kind instantiates only this
    // declaration, so the scalar branch is never formed (and vice versa).
    template<typename Kind, typename Order, concepts::shape Shape>
      requires(kumi::concepts::product_type<Kind>)
    as_bundle_t<Kind, Order, Shape> as_topology<Kind, Order, Shape>;
  }

  template<typename Kind, typename Order, concepts::shape Shape>
  using as_topology_t = decltype(__::as_topology<Kind, Order, Shape>);

  //==================================================================================================================
  /**
    @ingroup topology
    @brief The byte size of the region of `count` elements of kind `Kind` under `Order` over `Shape`

    Read from the axes' `region_bytes` : aligned field blocks for a product, a plain walk for a
    uniform one — the same formula covers both.
  **/
  //==================================================================================================================
  template<typename Kind, typename Order, concepts::shape Shape>
  static constexpr std::size_t region_bytes(kwk::config::position_type count) noexcept
  {
    using Ax = __::axes_of<Kind, Shape, Order>;
    return Ax::template region_bytes<Shape>(count);
  }

  //==================================================================================================================
  /**
    @ingroup topology
    @brief The topology of a freshly-built region of `count` elements of kind `Kind` under `Order`
  over `Shape`

    The value-level twin of `as_topology_t` : product `bundle` vs uniform bare `fiber` at origin 0.
  **/
  //==================================================================================================================
  template<typename Kind, typename Order, concepts::shape Shape>
  constexpr auto make_topology(kwk::config::position_type count)
  {
    if constexpr(kumi::concepts::product_type<Kind>)
      return kwk::make_bundle<Kind, Order, Shape>(count);
    else return as_fiber_t<Kind> {};
  }
}
