//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/concepts/layout.hpp>
#include <kiwaku/utility/layout/storage_order.hpp>

namespace kwk
{
  //====================================================================================================================
  /**
    @class tiler
    @ingroup meta-utility
    @brief Tiling modifier : a tiling scheme (the solver) bound to a tile's shape and stride.

    A `tiler` wraps a tiling *solver* (`kwk::pave` / `kwk::overlap`) together with the tile's
    shape and stride, which are carried by the type only (re-materialized as `Shape{}` /
    `Stride{}` when the tiler is applied). Applied to a layout through `layout[tiler]`, the
    solver rewrites the layout according to the scheme.

    @tparam T the solver (tiling scheme) type.
    @tparam Shape the tile's shape.
    @tparam Stride the tile's stride.
  **/
  //====================================================================================================================
  template<typename T, kwk::concepts::shape Shape, kwk::concepts::stride Stride> struct tiler : T
  {
    using solver_t = T;

    // The tile's shape/stride are carried by the type only (re-materialized as `Shape{}` /
    // `Stride{}` when the tiler is applied) : the single stored state is the solver itself.
    constexpr tiler(T solver, Shape const&, Stride const&) noexcept
        : T(solver)
    {
    }

    template<typename Self> [[nodiscard]] KWK_ABI constexpr decltype(auto) solver(this Self&& self)
    {
      using type = decltype(std::forward_like<Self>(std::declval<solver_t>()));
      return static_cast<type>(self);
    }
  };

  template<typename T, typename S, typename D>
  tiler(T, S&&, D&&) -> tiler<T, std::unwrap_ref_decay_t<S>, std::unwrap_ref_decay_t<D>>;

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief Paving tiling scheme : the full-tile grid merged with the per-leaf leftover.

    `(lhs / rhs) && (lhs % rhs)` : for a tensor-tiled layout `lhs == A * rhs`, the tensor
    quotient recovers the grid `A` of full tiles, and the remainder keeps what is left of each
    leaf mode after tiling (the tile's own modes degenerate to 0). The result is the nested
    `{ grid, leftover }` layout.
  **/
  //====================================================================================================================
  struct paving_t
  {
    template<kwk::concepts::layout Lhs, kwk::concepts::layout Rhs>
    constexpr auto operator()(Lhs&& lhs, Rhs&& rhs) const noexcept
    {
      return (lhs / rhs) && (lhs % rhs);
    }
  } inline constexpr pave;

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief Overlapping tiling scheme : the leading block merged with the per-leaf leftover.

    `(lhs - rhs) && (lhs % rhs)` : the direct-sum inverse takes the leading block (which keeps
    its own, unscaled stride) instead of the tensor quotient; the remainder is the same
    per-leaf leftover as in `kwk::pave`.
  **/
  //====================================================================================================================
  struct overlap_t
  {
    template<kwk::concepts::layout Lhs, kwk::concepts::layout Rhs>
    constexpr auto operator()(Lhs&& lhs, Rhs&& rhs) const noexcept
    {
      return (lhs - rhs) && (lhs % rhs);
    }
  } inline constexpr overlap;

  //====================================================================================================================
  /**
    @class tiles_t
    @ingroup meta-utility
    @brief Tiler factory : a tiling scheme CPO bound to a tile's shape and stride.

    `tiles(shape, stride)` (or `tiles(shape)`, with the canonical row-major stride) builds a
    `kwk::tiler` applying the wrapped scheme; `tiles[other_scheme]` switches the scheme. The
    built tiler is applied to a layout through `layout[tiler]`.

    @tparam T the solver (tiling scheme) type.

    ## Example:
    @include doc/tiler.cpp
  **/
  //====================================================================================================================
  template<typename T> struct tiles_t : T
  {
    using solver_t = T;

    template<typename Self> [[nodiscard]] KWK_ABI constexpr decltype(auto) solver(this Self&& self)
    {
      using type = decltype(std::forward_like<Self>(std::declval<solver_t>()));
      return static_cast<type>(self);
    }

    template<kwk::concepts::shape Shape>
    KWK_ABI constexpr auto operator()(Shape&& shp) const noexcept
    {
      return (*this)(shp, to_stride(shp, kwk::row_major_order));
    }

    template<kwk::concepts::shape Shape, kwk::concepts::stride Stride>
    KWK_ABI constexpr auto operator()(Shape&& shp, Stride&& srd) const noexcept
    {
      return kwk::tiler {solver(), shp, srd};
    }

    template<typename O> KWK_ABI constexpr auto operator[](O o) const noexcept
    {
      return kwk::tiles_t {o};
    }
  };

  template<typename T> tiles_t(T) -> tiles_t<T>;

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief Overlapping tiler CPO : `windows(shape)` / `windows(shape, stride)` build a
           `kwk::tiler` applying `kwk::overlap`.
  **/
  //====================================================================================================================
  inline constexpr tiles_t<overlap_t> windows {};

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief Paving tiler CPO : `tiles(shape)` / `tiles(shape, stride)` build a `kwk::tiler`
           applying `kwk::pave`.
  **/
  //====================================================================================================================
  inline constexpr tiles_t<paving_t>  tiles {};
}
