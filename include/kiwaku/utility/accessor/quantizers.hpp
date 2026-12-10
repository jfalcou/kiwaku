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
#include <kiwaku/traits/stage_traits.hpp>
#include <kiwaku/utility/accessor/recursion.hpp>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace kwk
{
  namespace __
  {
    //==================================================================================================================
    // Four real-leaf quantizers : all index results in config::index_type, no <cmath> (not reliably
    // constexpr).
    //==================================================================================================================
    // Floor toward -infinity, widened : static_cast truncates toward zero. Shared by round, nearest
    // and ceil (negated).
    template<std::floating_point T> constexpr std::int64_t floor_leaf(T x) noexcept
    {
      auto const trunc = static_cast<std::int64_t>(x);
      return x < static_cast<T>(trunc) ? trunc - 1 : trunc;
    }

    //==================================================================================================================
    // (pos, shape) -> pos stage : real leaves quantize onto the lattice, integral leaves pass
    // through.
    //==================================================================================================================
    struct floor_t
    {
      using element_type = floor_t;

      template<typename Position, typename Shape>
      static constexpr auto operator()(Position&& p, Shape const&) noexcept
      {
        return __::map_position(KIWAKU_FWD(p),
                                [](auto&& leaf) -> kwk::config::index_type
                                {
                                  using leaf_t = std::remove_cvref_t<decltype(leaf)>;
                                  if constexpr(std::floating_point<leaf_t>)
                                    return static_cast<kwk::config::index_type>(
                                        kwk::__::floor_leaf(static_cast<leaf_t>(leaf)));
                                  else return static_cast<kwk::config::index_type>(leaf);
                                });
      }
    };

    struct ceil_t
    {
      using element_type = ceil_t;

      template<typename Position, typename Shape>
      static constexpr auto operator()(Position&& p, Shape const&) noexcept
      {
        return __::map_position(KIWAKU_FWD(p),
                                [](auto&& leaf) -> kwk::config::index_type
                                {
                                  using leaf_t = std::remove_cvref_t<decltype(leaf)>;
                                  if constexpr(std::floating_point<leaf_t>)
                                    return static_cast<kwk::config::index_type>(
                                        -kwk::__::floor_leaf(-static_cast<leaf_t>(leaf)));
                                  else return static_cast<kwk::config::index_type>(leaf);
                                });
      }
    };

    struct round_t
    {
      using element_type = round_t;

      template<typename Position, typename Shape>
      static constexpr auto operator()(Position&& p, Shape const&) noexcept
      {
        return __::map_position(KIWAKU_FWD(p),
                                [](auto&& leaf) -> kwk::config::index_type
                                {
                                  using leaf_t = std::remove_cvref_t<decltype(leaf)>;
                                  if constexpr(std::floating_point<leaf_t>)
                                  {
                                    using rounding_t = std::common_type_t<leaf_t, double>;
                                    auto const x     = static_cast<rounding_t>(leaf);
                                    // Half-up hinge in magnitude : integer 0.5 growth toward the
                                    // origin's far side, odd symmetry keeping ties away from zero.
                                    if(x < rounding_t {0})
                                      return static_cast<kwk::config::index_type>(
                                          -kwk::__::floor_leaf(-x + rounding_t {0.5}));
                                    return static_cast<kwk::config::index_type>(
                                        kwk::__::floor_leaf(x + rounding_t {0.5}));
                                  }
                                  else return static_cast<kwk::config::index_type>(leaf);
                                });
      }
    };

    struct nearest_t
    {
      using element_type = nearest_t;

      template<typename Position, typename Shape>
      static constexpr auto operator()(Position&& p, Shape const&) noexcept
      {
        return __::map_position(KIWAKU_FWD(p),
                                [](auto&& leaf) -> kwk::config::index_type
                                {
                                  using leaf_t = std::remove_cvref_t<decltype(leaf)>;
                                  if constexpr(std::floating_point<leaf_t>)
                                  {
                                    auto const x  = static_cast<leaf_t>(leaf);
                                    auto const lo = kwk::__::floor_leaf(x);
                                    auto const fr = x - static_cast<leaf_t>(lo);
                                    // On the exact .5 tie the even neighbour wins (the IEEE
                                    // default).
                                    if(fr < leaf_t {0.5})
                                      return static_cast<kwk::config::index_type>(lo);
                                    if(fr > leaf_t {0.5})
                                      return static_cast<kwk::config::index_type>(lo + 1);
                                    return static_cast<kwk::config::index_type>(
                                        lo % 2 == 0 ? lo : lo + 1);
                                  }
                                  else return static_cast<kwk::config::index_type>(leaf);
                                });
      }
    };
  }

  // Role opt-in : the quantizers admit real coordinates and snap them back onto the lattice, so
  // they claim the continuous role directly (skipping the `continuous_t` carrier).
  template<> inline constexpr bool is_continuous_v<kwk::__::floor_t>   = true;
  template<> inline constexpr bool is_continuous_v<kwk::__::ceil_t>    = true;
  template<> inline constexpr bool is_continuous_v<kwk::__::round_t>   = true;
  template<> inline constexpr bool is_continuous_v<kwk::__::nearest_t> = true;

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Quantizer stage : quantizes real coordinates toward -infinity.

    The floor of 2.5 is 2 and of -2.5 is -3 : the largest lattice point below the coordinate.
  **/
  //====================================================================================================================
  inline constexpr __::floor_t     floor {};

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Quantizer stage : quantizes real coordinates toward +infinity.

    The ceil of 2.5 is 3 and of -2.5 is -2 : the smallest lattice point above the coordinate.
  **/
  //====================================================================================================================
  inline constexpr __::ceil_t      ceil {};

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Quantizer stage : quantizes real coordinates with ties away from zero.

    The round of 2.5 is 3 and of -2.5 is -3 : `std::round` semantics.
  **/
  //====================================================================================================================
  inline constexpr __::round_t     round {};

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Quantizer stage : quantizes real coordinates with ties to even (banker's rounding).

    The nearest of 2.5 is 2 and of 3.5 is 4 : on a half unit the even lattice point wins, the
    IEEE default.
  **/
  //====================================================================================================================
  inline constexpr __::nearest_t   nearest {};
} // namespace kwk
