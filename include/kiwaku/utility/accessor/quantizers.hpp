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
    /*
      Quantizer leaf rules : each policy quantizes one real leaf back onto the lattice. Only the
      fractional decision uses floating arithmetic — every index result stays in
      kwk::config::index_type and no <cmath> function is involved (std::floor / std::ceil /
      std::round are not reliably constexpr across the supported toolchains), so a whole quantizer
      stage remains constexpr-friendly. A real leaf must be finite and inside the
      kwk::config::index_type range : the truncation runs in a widened std::int64_t intermediate (a
      negative half-up round would otherwise push the cast operand past the narrow bound), which is
      undefined for NaN, ±inf or out-of-range magnitudes; the final narrow to
      kwk::config::index_type is exact for in-range results.

        floor   : towards -infinity.  floor( 2.5) == 2,  floor(-2.5) == -3.
        ceil    : towards +infinity.  ceil( 2.5) == 3,  ceil(-2.5) == -2.
        round   : ties away from 0.   round( 2.5) == 3,  round(-2.5) == -3.
        nearest : ties to even.       nearest(2.5) == 2, nearest(3.5) == 4.
    */
    //==================================================================================================================
    // The floor of a real leaf toward -infinity : static_cast truncates toward zero, so step down
    // one more when the value was negative-fractional. The truncation runs in the widened signed
    // intermediate (round and nearest add or negate half a unit, which would push the narrow cast
    // operand past the index bound), and the callers narrow the final in-range result. Shared by
    // the four quantizers — round, nearest and ceil (as the negated floor of the negated leaf)
    // are built on it.
    template<std::floating_point T> constexpr std::int64_t floor_leaf(T x) noexcept
    {
      auto const trunc = static_cast<std::int64_t>(x);
      return x < static_cast<T>(trunc) ? trunc - 1 : trunc;
    }

    //==================================================================================================================
    /*
      The quantizer stages : (pos, shape) -> pos coordinate-coordinate stages quantizing every
      real leaf of the position back onto the lattice before the sink, and passing an integral
      leaf through (it already is a lattice point). The shape plays no part in the quantization —
      it is consumed only so the stage honours the common coordinate-coordinate signature.
    */
    //==================================================================================================================
    struct floor_t
    {
      using element_type = floor_t;

      template<typename Position, typename Shape>
      static constexpr auto operator()(Position&& p, Shape const&) noexcept
      {
        return __::map_position(KWK_FWD(p),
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
        return __::map_position(KWK_FWD(p),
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
        return __::map_position(KWK_FWD(p),
                                [](auto&& leaf) -> kwk::config::index_type
                                {
                                  using leaf_t = std::remove_cvref_t<decltype(leaf)>;
                                  if constexpr(std::floating_point<leaf_t>)
                                  {
                                    auto const x = static_cast<leaf_t>(leaf);
                                    // Half-up hinge in magnitude : integer 0.5 growth toward the
                                    // origin's far side, odd symmetry keeping ties away from zero.
                                    if(x < leaf_t {0})
                                      return static_cast<kwk::config::index_type>(
                                          -kwk::__::floor_leaf(-x + leaf_t {0.5}));
                                    return static_cast<kwk::config::index_type>(
                                        kwk::__::floor_leaf(x + leaf_t {0.5}));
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
        return __::map_position(
            KWK_FWD(p),
            [](auto&& leaf) -> kwk::config::index_type
            {
              using leaf_t = std::remove_cvref_t<decltype(leaf)>;
              if constexpr(std::floating_point<leaf_t>)
              {
                auto const x  = static_cast<leaf_t>(leaf);
                auto const lo = kwk::__::floor_leaf(x); // the lower lattice point
                auto const fr = x - static_cast<leaf_t>(lo);
                // Split on the half unit : below .5 the floor, above it the
                // next integer, on the exact tie the even neighbour (banker's
                // rounding, the IEEE default).
                if(fr < leaf_t {0.5}) return static_cast<kwk::config::index_type>(lo);
                if(fr > leaf_t {0.5}) return static_cast<kwk::config::index_type>(lo + 1);
                return static_cast<kwk::config::index_type>(lo % 2 == 0 ? lo : lo + 1);
              }
              else return static_cast<kwk::config::index_type>(leaf);
            });
      }
    };
  }

  // Role opt-in : the quantizers are the pipeline's continuous front gate — they admit real
  // coordinates and snap them back onto the lattice, so they claim the continuous role directly
  // (the non-templated shortcuts that skip the continuous_t carrier).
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
