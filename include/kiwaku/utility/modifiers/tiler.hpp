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
    @brief Tiling solver paired with a tile's shape and stride

    A tiler derives from its solver `T`, such as `kwk::pave` or `kwk::overlap`. A solver is a
    callable on two layouts. The solver is the only state a tiler stores, since the constructor
    discards its shape and stride arguments. Only their types remain in the tiler, as `Shape` and
    `Stride`.

    Only the subscript `kwk::__::layout_t::operator[]` takes a tiler, and collections have no such
    subscript. The tile is built from default-constructed `Shape` and `Stride` objects. It keeps
    the extents and steps that are constants in these types, and its run-time ones are 0.

    @tparam T the solver type.
    @tparam Shape the tile shape type.
    @tparam Stride the tile stride type.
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
    @brief Tiling solver that returns the grid of a tensor product and the remainders

    The call on the layouts `lhs` and `rhs` returns `(lhs / rhs) && (lhs % rhs)`. When `lhs` is the
    tensor product `A * rhs`, the first block of the result is `A`, the tile grid.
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
    @brief Tiling solver that returns the first block of a layout and the remainders

    The call on the layouts `lhs` and `rhs` returns `(lhs - rhs) && (lhs % rhs)`. The first block of
    the result keeps the steps of `lhs`, where `kwk::pave` divides them, and the second block is the
    same as with `kwk::pave`.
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
    @brief Tiler factory for a solver

    The factory derives from its solver `T` and is used in three ways:
    - `f(shape)` returns a tiler whose tile has the row-major stride that `kwk::to_stride` computes.
    - `f(shape, stride)` returns a tiler whose tile has the stride `stride`.
    - `f[solver]` returns a factory of the tilers that use `solver`.

    @tparam T the solver type.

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
    @brief Factory of the tilers that use `kwk::overlap`
  **/
  //====================================================================================================================
  inline constexpr tiles_t<overlap_t> windows {};

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief Factory of the tilers that use `kwk::pave`
  **/
  //====================================================================================================================
  inline constexpr tiles_t<paving_t>  tiles {};
}
