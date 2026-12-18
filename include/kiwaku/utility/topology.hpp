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

  @defgroup kiwaku_developer_space Base Space
  @brief Components describing the memory of a collection and the place of a view in it

  A region describes the [base space](@ref kwk_dev_base_space) of a collection: the block levels
  of its records, and the extents of the table that a curve orders. A placement locates a slice of
  that table in it. The functions compute the block levels of a region and, from them, the bytes
  of each field of a [record](@ref kwk_dev_record).
**/
//======================================================================================================================

#include <kiwaku/utility/topology/fiber.hpp>
#include <kiwaku/utility/topology/bundle.hpp>
#include <kiwaku/utility/topology/region.hpp>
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
    template<typename Kind, typename Order, concepts::shape Shape, typename Stride>
    as_fiber_t<Kind> as_topology;

    template<typename Kind, typename Order, concepts::shape Shape, typename Stride>
      requires(kumi::concepts::product_type<Kind>)
    as_bundle_t<Kind, Order, Shape, Stride> as_topology<Kind, Order, Shape, Stride>;
  }

  template<typename Kind,
           typename Order,
           concepts::shape Shape,
           typename Stride = decltype(kwk::to_stride(std::declval<Shape>(), std::declval<Order>()))>
  using as_topology_t = decltype(__::as_topology<Kind, Order, Shape, Stride>);

  //==================================================================================================================
  /**
    @ingroup topology
    @brief The byte size of a region of elements of kind `Kind` under `Order`, over a shape and a
           stride

    The single construction-time sizing fact of a region, read from the trivialization's
    `region_bytes`.
  **/
  //==================================================================================================================
  template<typename Kind, typename Order, concepts::shape Shape, typename Stride>
  constexpr std::size_t region_bytes(Shape const& shp, Stride const& stride) noexcept
  {
    if constexpr(kumi::concepts::product_type<Kind>)
    {
      using inter_t = typename __::interleaving_of<std::remove_cvref_t<Order>>::type;
      return __::region_bytes<Kind>(__::make_levels<Kind, inter_t>(shp, stride),
                                    static_cast<std::size_t>(stride.cosize(shp)));
    }
    else return static_cast<std::size_t>(stride.cosize(shp)) * sizeof(Kind);
  }

  //==================================================================================================================
  /**
    @ingroup topology
    @brief The topology of a freshly-built region of elements of kind `Kind` under `Order`, over a
           shape and a stride

    The value-level twin of `as_topology_t` : product `bundle` vs uniform bare `fiber` at origin 0.
  **/
  //==================================================================================================================
  template<typename Kind, typename Order, concepts::shape Shape, typename Stride>
  constexpr auto make_topology([[maybe_unused]] Shape const&  shp,
                               [[maybe_unused]] Stride const& stride)
  {
    if constexpr(kumi::concepts::product_type<Kind>)
      return kwk::make_bundle<Kind, Order>(shp, stride);
    else return as_fiber_t<Kind> {};
  }
}
