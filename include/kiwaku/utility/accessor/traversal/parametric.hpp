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
#include <kiwaku/concepts/layout.hpp>
#include <kiwaku/detail/detail.hpp>
#include <kiwaku/traits/stage_traits.hpp>
#include <kiwaku/utility/layout/shape.hpp>

#include <kumi/kumi.hpp>

#include <cstddef>
#include <type_traits>
#include <utility>

namespace kwk
{
  namespace __
  {
    // ceil(log2) of a positive extent : bits needed to number `extent` consecutive positions (0
    // for a single-element axis, which contributes no bit).
    constexpr std::size_t sfc_bits(std::size_t extent)
    {
      std::size_t bits = 0;
      for(std::size_t s = extent - 1; s != 0; s >>= 1) ++bits;
      return bits;
    }

    // Z-order sink : interleaves the flattened leaves, fast axis at the least-significant bit
    // group ; extents come from the shape (stateless).
    struct morton_t
    {
      using element_type = morton_t;

      template<kumi::concepts::product_type P, auto... shp>
        requires(__::integral_position<std::remove_cvref_t<P>>)
      static constexpr auto operator()(P&& p, kwk::shape<shp...> const& sh)
      {
        auto const leafs = kumi::map([](auto const& c) { return static_cast<std::size_t>(c); },
                                     kumi::flatten_all(KIWAKU_FWD(p)));
        // Coordinate leaves cast to a uniform size_t tuple ; the extent leaves stay mixed.
        auto const dims  = kumi::flatten_all(sh);

        // The power-of-two / flat-offset contract is checked here, the sink's only consumer.
        kumi::for_each(
            [](auto const& e)
            {
              KIWAKU_ASSUME(
                  e != 0 && (e & (e - 1)) == 0,
                  "[KIWAKU] - kwk::morton requires power-of-two extents (the curve must cover "
                  "the shape exactly)");
            },
            dims);
        auto const widths = kumi::map(
            [](auto const& e) { return kwk::__::sfc_bits(static_cast<std::size_t>(e)); }, dims);
        auto const bits =
            kumi::fold_left([](std::size_t a, std::size_t b) { return a + b; }, widths, 0);
        KIWAKU_ASSUME(
            bits <= 8 * sizeof(std::size_t),
            "[KIWAKU] - kwk::morton requires a code space that fits in a flat offset (the "
            "curve must cover the shape exactly)");

        // Level t : one bit per axis still holding bits (width > t), the fast axis at the
        // least-significant end.
        auto const max_width =
            kumi::fold_left([](std::size_t a, std::size_t b) { return a > b ? a : b; }, widths, 0);

        std::size_t code  = 0;
        std::size_t level = 0; // the first bit of the current level
        for(std::size_t t = 0; t != max_width; ++t)
        {
          auto const m = kumi::fold_left(
              [ & ](std::size_t a, std::size_t w) { return a + (w > t); }, widths, 0);
          std::size_t rank = 0; // the alive axes emitted so far (the slow ones first)
          kumi::for_each(
              [ & ](auto const& leaf, std::size_t w)
              {
                if(w > t)
                {
                  if(((leaf >> t) & 1u) != 0) code |= std::size_t {1} << (level + (m - 1 - rank));
                  ++rank;
                }
              },
              leafs,
              widths);
          level += m;
        }
        return code;
      }
    };

    // Hilbert sink : the 2-D Skilling `xy2d` distance on a square power-of-two lattice read from
    // the shape (stateless).
    struct hilbert_t
    {
      using element_type = hilbert_t;

      template<kumi::concepts::product_type P, auto... shp>
        requires(__::integral_position<std::remove_cvref_t<P>>)
      static constexpr auto operator()(P&& p, kwk::shape<shp...> const& sh)
      {
        static_assert(kumi::size_v<typename kumi::result::flatten_all_t<kwk::shape<shp...>>> == 2,
                      "[KIWAKU] - kwk::hilbert requires a 2-D lattice (two flattened extents)");

        auto const coords = kumi::flatten_all(KIWAKU_FWD(p));
        auto const dims   = kumi::flatten_all(sh);
        auto const e0     = static_cast<std::size_t>(get<0>(dims));
        auto const e1     = static_cast<std::size_t>(get<1>(dims));
        // The extents are this sink's own contract — checked here, its only consumer : 0 is not a
        // power of two, and the code space (2^(2 * order) cells) must fit in a flat offset.
        KIWAKU_ASSUME(
            e0 != 0 && e0 == e1 && (e0 & (e0 - 1)) == 0,
            "[KIWAKU] - kwk::hilbert requires a square power-of-two lattice (the curve must "
            "cover the shape exactly)");

        auto const order = kwk::__::sfc_bits(e0);
        KIWAKU_ASSUME(
            2 * order <= 8 * sizeof(std::size_t),
            "[KIWAKU] - kwk::hilbert requires a code space that fits in a flat offset (the "
            "curve must cover the shape exactly)");

        std::size_t x = static_cast<std::size_t>(kumi::get<1>(coords)); // column (fast) axis
        std::size_t y = static_cast<std::size_t>(kumi::get<0>(coords)); // row (slow) axis

        std::size_t d = 0;
        if(order == 0) return d;
        // s walks the powers of two from 2^(order-1) down to 1. Spelled `(1 << order) >> 1` so a
        // 1x1 lattice (order 0) yields s = 0 and skips the loop without a shifted-by-overflow step.
        for(std::size_t s = (std::size_t {1} << order) >> 1; s != 0; s >>= 1)
        {
          auto const rx  = ((x & s) != 0) ? 1u : 0u;
          auto const ry  = ((y & s) != 0) ? 1u : 0u;
          d             += s * s * ((3u * rx) ^ ry);
          // rotate the block under (x, y) by quadrant : flip on rx, always swap on ry == 0. The
          // unsigned wraparound (s - 1 - x) mirrors the classic two's-complement implementation.
          if(ry == 0)
          {
            if(rx == 1)
            {
              x = s - 1 - x;
              y = s - 1 - y;
            }
            std::swap(x, y);
          }
        }
        return d;
      }
    };
  }

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief The parametric sink that orders the elements along the Morton curve of the shape

    The sink interleaves the bits of the flattened coordinates, and is given the shape in place of
    the stride. If an extent is not a power of two, or if the largest slot does not fit in a
    `std::size_t`, the behavior is undefined. Both conditions are checked by `KIWAKU_ASSUME`, and a
    coordinate is never compared with its extent.

    ## Example:
    @snippet{trimleft} doc/developer/accessor_internals.cpp morton
  **/
  //====================================================================================================================
  inline constexpr __::morton_t    morton                              = {};

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief The parametric sink that orders the elements of a square table along its Hilbert curve

    The sink is given the shape in place of the stride. A shape that does not have two flat
    extents is rejected by a `static_assert`. If the extents are not equal powers of two, or if
    the largest slot does not fit in a `std::size_t`, the behavior is undefined. Both conditions
    are checked by `KIWAKU_ASSUME`, and a coordinate is never compared with its extent.

    ## Example:
    @snippet{trimleft} doc/developer/accessor_internals.cpp hilbert
  **/
  //====================================================================================================================
  inline constexpr __::hilbert_t   hilbert                             = {};

  // Role opt-ins : the parametric sinks are traversals (terminal, unique sinks) that read the
  // shape instead of the stride, so the pipeline dispatches them on their own role.
  template<> inline constexpr bool is_traversal_v<kwk::__::morton_t>   = true;
  template<> inline constexpr bool is_parametric_v<kwk::__::morton_t>  = true;
  template<> inline constexpr bool is_traversal_v<kwk::__::hilbert_t>  = true;
  template<> inline constexpr bool is_parametric_v<kwk::__::hilbert_t> = true;
} // namespace kwk
