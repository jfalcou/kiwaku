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

    Wraps a tiling *solver* (`kwk::pave` / `kwk::overlap`) with the tile's shape and stride,
    carried by the type only ; `layout[tiler]` applies the rewrite.

    @tparam T the solver (tiling scheme) type.
    @tparam Shape the tile's shape.
    @tparam Stride the tile's stride.
  **/
  //====================================================================================================================
  template<typename T, kwk::concepts::shape Shape, kwk::concepts::stride Stride> struct tiler : T
  {
    using solver_t = T;

    // Shape/stride are carried by the type only : the single stored state is the solver.
    constexpr tiler(T solver, Shape const&, Stride const&) noexcept
        : T(solver)
    {
    }

    template<typename Self>
    [[nodiscard]] KIWAKU_ABI constexpr decltype(auto) solver(this Self&& self)
    {
      using type = decltype(kwk::__::forward_like<Self>(std::declval<solver_t>()));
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
    quotient recovers the grid `A` of full tiles, the remainder the per-leaf leftover.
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

    `(lhs - rhs) && (lhs % rhs)` : the direct-sum inverse keeps the leading block (with its own
    stride) instead of the tensor quotient ; the remainder matches `kwk::pave`.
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

    `tiles(shape)` takes the canonical row-major stride ; `tiles[scheme]` switches the scheme.

    @tparam T the solver (tiling scheme) type.

    ## Example:
    @include doc/tiler.cpp
  **/
  //====================================================================================================================
  template<typename T> struct tiles_t : T
  {
    using solver_t = T;

    template<typename Self>
    [[nodiscard]] KIWAKU_ABI constexpr decltype(auto) solver(this Self&& self)
    {
      using type = decltype(kwk::__::forward_like<Self>(std::declval<solver_t>()));
      return static_cast<type>(self);
    }

    template<kwk::concepts::shape Shape>
    KIWAKU_ABI constexpr auto operator()(Shape&& shp) const noexcept
    {
      return (*this)(shp, to_stride(shp, kwk::order::row_major));
    }

    template<kwk::concepts::shape Shape, kwk::concepts::stride Stride>
    KIWAKU_ABI constexpr auto operator()(Shape&& shp, Stride&& srd) const noexcept
    {
      return kwk::tiler {solver(), shp, srd};
    }

    template<typename O> KIWAKU_ABI constexpr auto operator[](O o) const noexcept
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
