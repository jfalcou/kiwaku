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
    // ceil(log2) of a positive extent : the number of bits needed to number `extent` consecutive
    // positions (0 for a single-element axis). Both curves pack the code space down to the product
    // of the extents, so a 1-element axis contributes no bit.
    constexpr std::size_t sfc_bits(std::size_t extent)
    {
      std::size_t bits = 0;
      for(std::size_t s = extent - 1; s != 0; s >>= 1) ++bits;
      return bits;
    }

    // Morton (Z-order) sink : interleaves the leaves of a flattened position — the LAST leaf (the
    // fast axis of the row-major lattice) at the least-significant bit group, mirroring the storage
    // order. The bits of the extents are split into per-axis levels, one per bit of each axis, so
    // axes of unequal depth interleave at successive levels and the whole curve is a bijection of
    // the index domain onto `[0, product of extents)` (the code space is exactly the buffer size).
    // The extents are read from the shape the pipeline threads through — the collection's own —
    // so the sink is stateless and never holds a second copy of it. Requires per-axis power-of-two
    // extents and a code space that fits in a flat offset : the bijection holds only for such
    // shapes — a wider extent interleaves a bit the lattice cannot hold and its codes escape the
    // buffer, so the sink reports such a shape with KWK_ERROR. The curve index is the point's own
    // code; the (flat) linear order is the special case where every group collapses to its axis
    // bits (1-D, or equidepth axes) — never assumed, always recomputed.
    //
    // A coordinate leaf must be a non-negative integer inside its extent; the sink maps a (possibly
    // nested) position by flattening it, then running the mixed-radix bit interleave.
    struct morton_t
    {
      using element_type = morton_t;

      template<kumi::concepts::product_type P, auto... shp>
      static constexpr auto operator()(P&& p, kwk::shape<shp...> const& sh)
      {
        auto const leafs = kumi::map([](auto const& c) { return static_cast<std::size_t>(c); },
                                     kumi::flatten_all(KWK_FWD(p)));
        // The extent leaves stay mixed (constant / integral): every consumer below accepts them
        // through constant's converting operator. The coordinate leaves, by contrast, may be real
        // (a finite space), so they are cast to a uniform size_t tuple.
        auto const dims  = kumi::flatten_all(sh);

        // The extents are this sink's own contract — checked here, its only consumer : 0 is not a
        // power of two, and the curve's code space (the sum of the axis bits) must fit in a flat
        // offset.
        kumi::for_each(
            [](auto const& e)
            {
              if(e == 0 || (e & (e - 1)) != 0)
                KWK_ERROR("[KWK] - kwk::morton requires power-of-two extents (the curve must cover "
                          "the shape exactly)");
            },
            dims);
        auto const widths = kumi::map(
            [](auto const& e) { return kwk::__::sfc_bits(static_cast<std::size_t>(e)); }, dims);
        auto const bits =
            kumi::fold_left([](std::size_t a, auto const& b) { return a + b; }, widths, 0);
        if(bits > 8 * sizeof(std::size_t))
          KWK_ERROR("[KWK] - kwk::morton requires a code space that fits in a flat offset (the "
                    "curve must cover the shape exactly)");

        // The level structure : level t owns one bit per axis still holding bits (width > t), the
        // fast axis at the least-significant end of the level — level by level the code space is
        // exactly the product of the extents. The levels walk at runtime (the extents are
        // dynamic); the per-axis pass is unrolled by kumi.
        auto const max_width =
            kumi::fold_left([](std::size_t a, auto const& b) { return a > b ? a : b; }, widths, 0);

        std::size_t code  = 0;
        std::size_t level = 0; // the first bit of the current level
        for(std::size_t t = 0; t != max_width; ++t)
        {
          auto const m = kumi::fold_left(
              [ & ](std::size_t a, auto const& w) { return a + (w > t); }, widths, 0);
          std::size_t rank = 0; // the alive axes emitted so far (the slow ones first)
          kumi::for_each(
              [ & ](auto const& leaf, auto const& w)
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

    // Hilbert (space-filling) sink : the 2-D Skilling `xy2d` map (d = the distance along the
    // curve) on a square lattice. The order is the bits of the (single power-of-two) side; the
    // FIRST flattened leaf is the row (slow) axis y, the LAST the column (fast) axis x, so the
    // curve's low-order steps run along the same direction as the storage. The side is read from
    // the shape the pipeline threads through — the collection's own — so the sink is stateless.
    // Requires a square power-of-two 2-D lattice whose code space fits in a flat offset : the
    // curve covers `2^order x 2^order` cells exactly, one per bit of the code — a non-square or
    // non power-of-two lattice leaves codes outside the buffer (or re-uses cells), so the sink
    // reports such a shape with KWK_ERROR. The classic `rot` flip uses unsigned wraparound
    // (s - 1 - x); that is intentional and well-defined.
    struct hilbert_t
    {
      using element_type = hilbert_t;

      template<kumi::concepts::product_type P, auto... shp>
      static constexpr auto operator()(P&& p, kwk::shape<shp...> const& sh)
      {
        static_assert(kumi::size_v<typename kumi::result::flatten_all_t<kwk::shape<shp...>>> == 2,
                      "[KWK] - kwk::hilbert requires a 2-D lattice (two flattened extents)");

        auto const coords = kumi::flatten_all(KWK_FWD(p));
        auto const dims   = kumi::flatten_all(sh);
        auto const e0     = static_cast<std::size_t>(kumi::get<0>(dims));
        auto const e1     = static_cast<std::size_t>(kumi::get<1>(dims));
        // The extents are this sink's own contract — checked here, its only consumer : 0 is not a
        // power of two, and the code space (2^(2 * order) cells) must fit in a flat offset.
        if(e0 == 0 || e0 != e1 || (e0 & (e0 - 1)) != 0)
          KWK_ERROR("[KWK] - kwk::hilbert requires a square power-of-two lattice (the curve must "
                    "cover the shape exactly)");

        auto const order = kwk::__::sfc_bits(e0);
        if(2 * order > 8 * sizeof(std::size_t))
          KWK_ERROR("[KWK] - kwk::hilbert requires a code space that fits in a flat offset (the "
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
    @brief The Morton (Z-order) parametric traversal sink.

    `kwk::traversal = kwk::morton` orders the (flattened) leaves of a position along the Z-order
    of the collection's shape — the fast (row-major) axis at the least-significant bit group —
    into a flat element offset. The extents are read from the shape the pipeline threads through
    and the stride is never read. Preconditions : every per-axis extent is a power of two (the
    curve covers the buffer exactly once) — a wider extent leaves codes outside the buffer and
    is rejected (KWK_ERROR) — the sum of the axis bits fits in a flat offset, and coordinates
    are non-negative integral leaves inside their extents.

    ## Example:
    @include doc/coordinate.cpp
  **/
  //====================================================================================================================
  inline constexpr __::morton_t    morton                              = {};

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief The Hilbert parametric traversal sink, over a 2-D square shape.

    `kwk::traversal = kwk::hilbert` maps the point (row leaf, column leaf) of a position to the
    distance `d` along the 2-D Skilling space-filling curve of the collection's shape, which
    becomes the flat element offset. The side is read from the shape the pipeline threads through
    and the stride is never read. Preconditions : the shape flattens to exactly two axes of
    equal power-of-two extent (the curve covers the `2^order x 2^order` lattice once) — a
    non-square or non power-of-two lattice is rejected (KWK_ERROR) — the code space (side <=
    2^32) fits in a flat offset, and coordinates are non-negative integral leaves inside their
    extents.

    ## Example:
    @include doc/coordinate.cpp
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
