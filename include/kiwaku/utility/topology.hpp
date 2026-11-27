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

  The topology module is the UMBRELLA over its two backends : a `fiber` (a metadata-bearing
  position unit over a shared base — the topology of a scalar / single-leaf space) and the
  `bundle` (the "sheaf" carving a shared blob into per-field fibers — the topology of a product
  space). Each backend keeps its own specific semantics in its own header (`topology/fiber.hpp`,
  `topology/bundle.hpp`); the umbrella holds the product/scalar dispatch between the two. The
  module is the SINGLE authority for per-element byte addressing : the read routes through the
  space's axes (the byte world, `layout/axes.hpp`), the fibers carry the per-leaf origins, and
  the region sizing is the axes' `region_bytes` fact.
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
    @brief The topology of a SCALAR (uniform) space of kind `Kind` : the bare fiber at origin 0

    A uniform kind is ONE leaf : its topology is the single bare `fiber` over the kind itself
    at origin 0 (empty and EBO-able, so a scalar collection adds no bytes) — a one-fiber space
    is ALWAYS a bare fiber, never a one-fiber bundle.
  **/
  //==================================================================================================================
  template<typename Kind> using as_fiber_t = kwk::fiber_t<Kind, 0>;

  //==================================================================================================================
  /**
    @ingroup topology
    @brief The topology of a space of kind `Kind` under the storage order `Order` over `Shape`

    The SINGLE product/scalar dispatch between the two topology backends : a product kind is a
    `bundle` (one fiber per flattened leaf at its own origin; the index-dependent byte world is
    the space's AXES, not a topology parameter); a uniform (scalar) kind is the single
    BARE `fiber` at origin 0. The kind's own product-ness is the decision: every dispatch site
    keys on `kumi::concepts::product_type<Kind>` itself, never on a per-backend flag.

    The dispatch is the DECLARATION-ONLY variable template `__::as_topology` (never defined : no
    value is ever constructed or referenced). The scalar branch is the primary template; the
    product branch is the constrained partial specialization, each naming its type explicitly.
    Naming `__::as_topology<...>` instantiates only the SELECTED declaration, so the
    non-selected backend is never formed — an alias-argument conditional (the old
    `__::conditional_t`) expanded both its branches when named and fired the bundle's
    product-only `static_assert` for a scalar kind. `as_topology_t` reads the selected type
    with `decltype` and needs no `remove_cvref_t` : the declarations carry the plain backend
    types, not constructed values.
  **/
  //==================================================================================================================
  namespace __
  {
    // The scalar branch : a declaration only, never defined.
    template<typename Kind, typename Order, concepts::shape Shape> as_fiber_t<Kind> as_topology;

    // The product branch : naming as_topology<...> for a product kind instantiates only this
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

    The single construction-time sizing fact of the (kind, shape, order) triple, read from the
    space's own axes' `region_bytes` — the aligned field blocks of a product (flat SoA, the
    blocked run, or the record run), the plain walk for a uniform one. The one degenerate space
    the axes cannot size is the 0-D uniform one (its axes name no element, `naxes == 0`) : there
    the region is the plain `count * sizeof` walk. A product kind always carries its field axis,
    so it is sized by the axes too — the `naxes > 0` test is the single discriminator.
  **/
  //==================================================================================================================
  template<typename Kind, typename Order, concepts::shape Shape>
  static constexpr std::size_t region_bytes(kwk::config::position_type count) noexcept
  {
    using Ax = __::axes_of<Kind, Shape, Order>;
    if constexpr(Ax::naxes > 0) return Ax::template region_bytes<Shape>(count);
    else return static_cast<std::size_t>(count) * sizeof(Kind);
  }

  //==================================================================================================================
  /**
    @ingroup topology
    @brief The topology of a freshly-built region of `count` elements of kind `Kind` under
           `Order` over `Shape`

    The value-level twin of `as_topology_t` — the same single product/scalar dispatch, building
    the value : a product kind is the `make_bundle` value (one fiber per flattened leaf at its
    origin in the region), a uniform kind is the single bare fiber at origin 0.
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
