//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

#include <array>
#include <cstddef>
#include <type_traits>

using namespace kwk::literals;

//==================================================================================================
// The quantizers (kwk::floor / kwk::ceil / kwk::round / kwk::nearest) are the pipeline's continuous
// front gate : they admit real (fractional) coordinates and snap every real leaf back onto the
// lattice before the boundary and the sink see it — a (pos, shape) -> pos coordinate stage, with
// a distinct ties policy :
//
//   floor   : toward -infinity — floor( 2.5) == 2,  floor(-2.5) == -3.
//   ceil    : toward +infinity — ceil( 2.5) == 3,  ceil(-2.5) == -2.
//   round   : ties away from zero — round( 2.5) == 3, round(-2.5) == -3.
//   nearest : ties to even (banker's) — nearest(2.5) == 2, nearest(3.5) == 4, nearest(-3.5) == -4.
//
// Any other (pos, shape) -> pos callable takes the same front-gate slot through the
// kwk::__::continuous_t carrier, which the kwk::continuous setting wraps automatically.
//==================================================================================================

// Per-axis shape/stride reads route through the shape's own get<>.
constexpr auto len = [](auto&& s, auto i)
{ return static_cast<std::ptrdiff_t>(get<i.value>(KWK_FWD(s))); };

TTS_CASE("quantizer : the standalone stage call quantizes every real leaf")
{// floor quantizes toward -infinity : the fractional value steps down, the integral one passes
 // through.
 {constexpr auto r = kwk::floor(kumi::tuple {2.5, -2.5, 2.0}, kwk::shape {8_c, 8_c, 8_c});
TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(r)), std::ptrdiff_t {2});
TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<1>(r)), std::ptrdiff_t {-3});
TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<2>(r)), std::ptrdiff_t {2});
}

// ceil quantizes toward +infinity : the fractional value steps up, the integral one passes
// through.
{
  constexpr auto r = kwk::ceil(kumi::tuple {2.5, -2.5, 2.0, -3.0}, kwk::shape {8_c, 8_c, 8_c, 8_c});
  TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(r)), std::ptrdiff_t {3});
  TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<1>(r)), std::ptrdiff_t {-2});
  TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<2>(r)), std::ptrdiff_t {2});
  TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<3>(r)), std::ptrdiff_t {-3});
}

// round quantizes ties away from zero (std::round semantics).
{
  constexpr auto r = kwk::round(kumi::tuple {2.5, -2.5, 2.4}, kwk::shape {8_c, 8_c, 8_c});
  TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(r)), std::ptrdiff_t {3});
  TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<1>(r)), std::ptrdiff_t {-3});
  TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<2>(r)), std::ptrdiff_t {2});
}

// nearest quantizes ties to even (banker's rounding) : the even lattice point wins on a half
// unit.
{
  constexpr auto r = kwk::nearest(kumi::tuple {2.5, 3.5, -2.5, -3.5, 0.5, 1.5},
                                  kwk::shape {8_c, 8_c, 8_c, 8_c, 8_c, 8_c});
  TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(r)), std::ptrdiff_t {2});
  TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<1>(r)), std::ptrdiff_t {4});
  TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<2>(r)), std::ptrdiff_t {-2});
  TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<3>(r)), std::ptrdiff_t {-4});
  TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<4>(r)), std::ptrdiff_t {0});
  TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<5>(r)), std::ptrdiff_t {2});
}
}
;

TTS_CASE("quantizer : integral leaves pass through and nesting recurses per-leaf")
{
  // An already-integral position is a lattice point : every policy maps it to itself.
  {
    constexpr auto r = kwk::floor(kumi::tuple {3, 7}, kwk::shape {8_c, 8_c});
    TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(r)), std::ptrdiff_t {3});
    TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<1>(r)), std::ptrdiff_t {7});
  }

  // A scalar (flat offset) position takes the same leaf path as a tuple leaf.
  TTS_CONSTEXPR_EQUAL(kwk::nearest(2.5, kwk::shape {8_c}), std::ptrdiff_t {2});
  TTS_CONSTEXPR_EQUAL(kwk::round(7, kwk::shape {8_c}), std::ptrdiff_t {7});
  TTS_CONSTEXPR_EQUAL(kwk::ceil(-3.5, kwk::shape {8_c}), std::ptrdiff_t {-3});

  // A nested (product of products) position recurses down to the leaves.
  {
    constexpr auto r = kwk::nearest(
        kumi::tuple {
            1.5, kumi::tuple {2.5, 0.5}
    },
        kwk::shape {2_c, 3_c});
    TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(r)), std::ptrdiff_t {2});
    TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(kumi::get<1>(r))),
                        std::ptrdiff_t {2});
    TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<1>(kumi::get<1>(r))),
                        std::ptrdiff_t {0});
  }
};

TTS_CASE("quantizer : the family claims the continuous role with the chain facts")
{
  using opt_t = std::remove_cvref_t<decltype(kwk::floor)>;

  // Every quantization policy opts into the continuous role : it is the front gate for real
  // coordinates.
  TTS_EXPECT(kwk::is_continuous_v<opt_t>);
  TTS_EXPECT(kwk::is_continuous_v<kwk::__::ceil_t>);
  TTS_EXPECT(kwk::is_continuous_v<kwk::__::round_t>);
  TTS_EXPECT(kwk::is_continuous_v<kwk::__::nearest_t>);

  // The other roles are not continuous.
  TTS_EXPECT(!kwk::is_continuous_v<kwk::__::affine_t>);
  TTS_EXPECT(!kwk::is_continuous_v<kwk::__::boundary_option<kwk::__::clamp_t>>);

  // The quantizer pipeline is concrete : one continuous front gate, one terminal sink.
  using pipe_t = decltype(kwk::nearest | kwk::affine);
  TTS_TYPE_IS(pipe_t, (kwk::pipeline<kwk::__::nearest_t, kwk::__::affine_t>));
  TTS_CONSTEXPR_EQUAL(pipe_t::continuous, true);
  TTS_CONSTEXPR_EQUAL(pipe_t::continuous_count, std::size_t {1});
  TTS_CONSTEXPR_EQUAL(pipe_t::sink_count, std::size_t {1});
  TTS_EXPECT(pipe_t::sink_is_last);
};

TTS_CASE("quantizer : the front gate chain resolves real coordinates")
{
  // The quantizer admits a real coordinate, snaps it onto the lattice (nearest ties to even), the
  // affine sink flattens the resulting lattice point.
  constexpr auto v = kwk::nearest | kwk::affine;

  {
    constexpr std::size_t r = v.resolve(kumi::tuple {2.5}, kwk::shape {4_c}, kwk::stride {1_c});
    TTS_CONSTEXPR_EQUAL(r, std::size_t {2});
  }
  {
    constexpr std::size_t r = v.resolve(kumi::tuple {3.5}, kwk::shape {4_c}, kwk::stride {1_c});
    TTS_CONSTEXPR_EQUAL(r, std::size_t {4});
  }

  // An integral coordinate flows through the quantizer untouched.
  {
    constexpr std::size_t r = v.resolve(kumi::tuple {3}, kwk::shape {4_c}, kwk::stride {1_c});
    TTS_CONSTEXPR_EQUAL(r, std::size_t {3});
  }

  // floor, ceil and round impose their own ties on the same chain.
  {
    constexpr auto        f = kwk::floor | kwk::affine;
    constexpr std::size_t r = f.resolve(kumi::tuple {2.5}, kwk::shape {4_c}, kwk::stride {1_c});
    TTS_CONSTEXPR_EQUAL(r, std::size_t {2});
  }
  {
    constexpr auto        c = kwk::ceil | kwk::affine;
    constexpr std::size_t r = c.resolve(kumi::tuple {2.1}, kwk::shape {4_c}, kwk::stride {1_c});
    TTS_CONSTEXPR_EQUAL(r, std::size_t {3});
  }
  {
    constexpr auto        u = kwk::round | kwk::affine;
    constexpr std::size_t r = u.resolve(kumi::tuple {2.5}, kwk::shape {4_c}, kwk::stride {1_c});
    TTS_CONSTEXPR_EQUAL(r, std::size_t {3});
  }
};

TTS_CASE("quantizer : the domain stays the full extent and the stage is a stateless byte")
{
  // The quantizer chain reports the plain [0, E) window : quantization changes nothing about what
  // indexes() enumerates.
  {
    auto w = (kwk::floor | kwk::affine).domain(kwk::shape {5_c});
    TTS_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(w.base)), 0);
    TTS_EQUAL(len(w.box.shape(), kumi::index<0>), 5);
    TTS_EQUAL(len(w.box.stride(), kumi::index<0>), 1);
  }

  // indexes() enumerates the same extent as a boundary-free chain.
  {
    auto        v     = kwk::nearest | kwk::affine;
    std::size_t count = 0;
    for(auto i: v.indexes(0, kwk::shape {5_c}))
    {
      static_cast<void>(i);
      ++count;
    }
    TTS_EQUAL(count, std::size_t {5});
  }

  // The quantizers are stateless : an empty stage member collapses the chain to its byte.
  TTS_CONSTEXPR_EQUAL(sizeof(kwk::__::floor_t), std::size_t {1});
  TTS_CONSTEXPR_EQUAL(sizeof(kwk::__::ceil_t), std::size_t {1});
  TTS_CONSTEXPR_EQUAL(sizeof(kwk::__::nearest_t), std::size_t {1});
  TTS_CONSTEXPR_EQUAL(sizeof(decltype(kwk::nearest | kwk::affine)), std::size_t {1});
};

TTS_CASE("continuous : the carrier wraps a user callable into the front gate")
{
  // A (pos, shape) -> pos callable is not a continuous stage on its own...
  constexpr auto truncate = [](auto&& p, auto const&)
  {
    return kwk::__::map_position(KWK_FWD(p),
                                 [](auto&& l) { return static_cast<std::ptrdiff_t>(l); });
  };
  using lambda_t  = std::decay_t<decltype(truncate)>;
  using carrier_t = kwk::__::continuous_t<lambda_t>;
  TTS_EXPECT(!kwk::is_continuous_v<lambda_t>);

  // ...but the carrier claims the role and forwards the (pos, shape) call verbatim.
  constexpr auto c = carrier_t {truncate};
  TTS_EXPECT(kwk::is_continuous_v<carrier_t>);
  TTS_TYPE_IS(carrier_t::element_type, carrier_t);

  // The call reaches the carried callable : the leaves truncate toward zero.
  {
    auto r = c(kumi::tuple {2.9, -2.9}, kwk::shape {8_c, 8_c});
    TTS_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(r)), std::ptrdiff_t {2});
    TTS_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<1>(r)), std::ptrdiff_t {-2});
  }

  // The carrier composes into a pipeline and resolves through the carried callable.
  {
    constexpr auto v = c | kwk::affine;
    using p          = decltype(c | kwk::affine);
    TTS_TYPE_IS(p, (kwk::pipeline<kwk::__::continuous_t<lambda_t>, kwk::__::affine_t>));
    TTS_CONSTEXPR_EQUAL(p::continuous, true);
    TTS_CONSTEXPR_EQUAL(p::continuous_count, std::size_t {1});
    constexpr std::size_t r = v.resolve(kumi::tuple {2.9}, kwk::shape {8_c}, kwk::stride {1_c});
    TTS_CONSTEXPR_EQUAL(r, std::size_t {2});
  }

  // An empty lambda keeps the carrier a stateless byte.
  TTS_CONSTEXPR_EQUAL(sizeof(carrier_t), std::size_t {1});
};

TTS_CASE("continuous : the collection-level setting quantizes end to end")
{// kwk::continuous = kwk::floor folds the quantizer into the front of the chain : a real
 // position is snapped onto the lattice before the sink flattens it.
 {std::array<float, 6> ref = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
auto t = kwk::table(kwk::source = ref, kwk::shape {6_c}, kwk::continuous = kwk::floor);
TTS_EQUAL((t[ 2.9 ]), 3.f); // floor(2.9) = 2 -> the third element
TTS_EQUAL((t[ 5.9 ]), 6.f); // floor(5.9) = 5 -> the last element
TTS_EQUAL((t[ 0.0 ]), 1.f); // an integral leaf passes through
}

// round imposes its own ties end to end : round(2.5) = 3.
{
  std::array<float, 6> ref = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto t = kwk::table(kwk::source = ref, kwk::shape {6_c}, kwk::continuous = kwk::round);
  TTS_EQUAL((t[ 2.5 ]), 4.f); // round(2.5) = 3 -> the fourth element
}

// ceil steps the fractional coordinate up end to end : ceil(2.1) = 3.
{
  std::array<float, 6> ref = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto t = kwk::table(kwk::source = ref, kwk::shape {6_c}, kwk::continuous = kwk::ceil);
  TTS_EQUAL((t[ 2.1 ]), 4.f); // ceil(2.1) = 3 -> the fourth element
  TTS_EQUAL((t[ 4.9 ]), 6.f); // ceil(4.9) = 5 -> the last element (up, where truncation lands on 4)
  TTS_EQUAL((t[ 2.0 ]), 3.f); // an integral leaf passes through
}

// A user callable takes the same slot : the setting wraps it in the continuous_t carrier. With
// clamp, the truncated negative real is projected back to the origin.
{
  std::array<float, 6> ref = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto                 t   = kwk::table(
      kwk::source = ref,
      kwk::shape {6_c},
      kwk::boundary = kwk::clamp,
      kwk::continuous =
          [](auto&& p, auto const&)
      {
        return kwk::__::map_position(KWK_FWD(p),
                                     [](auto&& l) { return static_cast<std::ptrdiff_t>(l); });
      });
  TTS_EQUAL((t[ 2.9 ]), 3.f);  // truncation toward zero
  TTS_EQUAL((t[ -2.9 ]), 1.f); // -2.9 -> -2 -> clamp -> 0
}
}
;

//==================================================================================================
// The end-to-end combinations : the continuous front gate composes with the origin, the
// boundaries and the sinks — the chain order is continuous -> origin shift -> boundary -> sink,
// so the snap always happens first. Where the gate is absent, the finite space truncates real
// leaves instead.
//==================================================================================================

TTS_CASE("quantizer : nearest snaps a 2-D tap end to end")
{
  std::array<float, 9> ref = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f, 8.f, 9.f};
  auto t = kwk::table(kwk::source = ref, kwk::shape {3_c, 3_c}, kwk::continuous = kwk::nearest);

  // Each real leaf snaps onto its own lattice point (ties to even) before the affine sink.
  TTS_EQUAL((t[ 2.4, 0.4 ]), 7.f); // (2, 0) -> flat 6
  TTS_EQUAL((t[ 0.5, 1.5 ]), 3.f); // ties to even : (0, 2) -> flat 2
  TTS_EQUAL((t[ 1.5, 1.5 ]), 9.f); // (2, 2) -> flat 8
  TTS_EQUAL((t[ 0, 2 ]), 3.f);     // integral leaves pass through
};

TTS_CASE("quantizer : the front gate composes with every traversal sink")
{// 4x4, ref[k] = k + 1 : the quantizer snaps the real tap onto the lattice, then each sink
 // flattens the snapped point in its own order — the same tap reads a different cell per sink.
 {std::array<float, 16> ref {};
for(std::size_t k = 0; k != 16; ++k) ref[ k ] = static_cast<float>(k + 1);

// Affine : flat = i * 4 + j.
auto ta = kwk::table(kwk::source = ref, kwk::shape {4_c, 4_c}, kwk::continuous = kwk::nearest);
TTS_EQUAL((ta[ 1.4, 0.2 ]), 5.f); // (1, 0) -> flat 4
TTS_EQUAL((ta[ 0.4, 1.2 ]), 2.f); // (0, 1) -> flat 1
TTS_EQUAL((ta[ 1.4, 1.2 ]), 6.f); // (1, 1) -> flat 5

// Morton : the fast axis takes the low bit group — (1, 0) is code 2, (0, 1) code 1,
// (1, 1) code 3.
auto tm = kwk::table(kwk::source = ref,
                     kwk::shape {4_c, 4_c},
                     kwk::continuous = kwk::nearest,
                     kwk::traversal  = kwk::morton);
TTS_EQUAL((tm[ 1.4, 0.2 ]), 3.f); // (1, 0) -> code 2
TTS_EQUAL((tm[ 0.4, 1.2 ]), 2.f); // (0, 1) -> code 1
TTS_EQUAL((tm[ 1.4, 1.2 ]), 4.f); // (1, 1) -> code 3

// Hilbert : the 4x4 Skilling curve — (1, 0) is code 3, (0, 1) code 1, (1, 1) code 2.
auto th = kwk::table(kwk::source = ref,
                     kwk::shape {4_c, 4_c},
                     kwk::continuous = kwk::nearest,
                     kwk::traversal  = kwk::hilbert);
TTS_EQUAL((th[ 1.4, 0.2 ]), 4.f); // (1, 0) -> code 3
TTS_EQUAL((th[ 0.4, 1.2 ]), 2.f); // (0, 1) -> code 1
TTS_EQUAL((th[ 1.4, 1.2 ]), 3.f); // (1, 1) -> code 2
}
}
;

TTS_CASE("quantizer : a 1-based origin shifts after the snap")
{
  // The chain runs continuous -> shift -> sink : the quantizer snaps the logical coordinate, the
  // origin shift then maps it to the physical one. round(x - 1) = round(x) - 1 for every x >= 1,
  // so only a half-tie below the base distinguishes the orders : the t[0.5] tap snaps to 1
  // (physical 0), while a shift-first chain would round 0.5 - 1 = -0.5 to -1, outside the
  // physical domain.
  std::array<float, 4> ref = {1.f, 2.f, 3.f, 4.f};
  auto                 t   = kwk::table(
      kwk::source = ref, kwk::shape {4_c}, kwk::fortran_index, kwk::continuous = kwk::round);

  TTS_EQUAL(t[ 1.6 ], 2.f); // round(1.6) = 2 -> physical 1
  TTS_EQUAL(t[ 1.4 ], 1.f); // round(1.4) = 1 -> physical 0
  TTS_EQUAL(t[ 3.6 ], 4.f); // round(3.6) = 4 -> physical 3
  TTS_EQUAL(t[ 4.4 ], 4.f); // round(4.4) = 4 -> physical 3
  TTS_EQUAL(t[ 0.5 ], 1.f); // round(0.5) = 1 -> physical 0 : the order pin
};

TTS_CASE("quantizer : the snap runs before the boundary projection")
{// The quantizer snaps the real leaf onto the lattice; the boundary then projects the integer.
 // The mirror tap pins the quantize-then-project order : a project-then-snap order would reflect
 // the fractional value first and land on a different cell (the floor commutes with the other
 // projections at integer edges, so only the mirror tap discriminates).
 {std::array<float, 4> ref = {1.f, 2.f, 3.f, 4.f};

// clamp : in-cell snaps read the cell, out-of-range snaps clamp onto the edge.
auto tc = kwk::table(kwk::source = ref,
                     kwk::shape {4_c},
                     kwk::boundary   = kwk::clamp,
                     kwk::continuous = kwk::floor);
TTS_EQUAL(tc[ 3.7 ], 4.f);  // floor(3.7) = 3 -> fourth element
TTS_EQUAL(tc[ 4.2 ], 4.f);  // floor(4.2) = 4 -> clamp -> 3
TTS_EQUAL(tc[ -0.9 ], 1.f); // floor(-0.9) = -1 -> clamp -> 0

// wrap : the fold applies to the snapped lattice point.
auto tw = kwk::table(kwk::source = ref,
                     kwk::shape {4_c},
                     kwk::boundary   = kwk::wrap,
                     kwk::continuous = kwk::floor);
TTS_EQUAL(tw[ -0.9 ], 4.f); // floor(-0.9) = -1 -> wrap -> 3
TTS_EQUAL(tw[ 4.9 ], 1.f);  // floor(4.9) = 4 -> wrap -> 0

// mirror : the reflection applies to the snapped lattice point.
auto tm = kwk::table(kwk::source = ref,
                     kwk::shape {4_c},
                     kwk::boundary   = kwk::mirror,
                     kwk::continuous = kwk::floor);
TTS_EQUAL(tm[ 3.7 ], 4.f);  // floor(3.7) = 3 -> in cell
TTS_EQUAL(tm[ -1.9 ], 3.f); // floor(-1.9) = -2 -> mirror -> 2
}

// The quantizer x extend (halo) combination is pinned end to end in
// test/unit/collection/boundary/ghost_cells.cpp.
}
;

TTS_CASE("quantizer : the finite space truncates real leaves, the partial path truncates too")
{// Without a continuous gate the space is finite : a real leaf truncates toward zero instead of
 // being quantized, and a pack may mix integral and real indices. A partial index (fewer indices
 // than ndim) never enters the pipeline : it truncates toward zero on the sub-view offset, so a
 // quantized full pack and the same partial tap can land on different rows.
 {std::array<float, 12> ref {};
for(std::size_t k = 0; k != 12; ++k) ref[ k ] = static_cast<float>(k + 1);

// Finite 4x3 : the full pack flattens the mixed position in a single inner product and truncates
// the resulting offset (1.5 * 3 + 2 = 6.5 -> 6), while the partial tap truncates the row leaf
// (2.6 -> 2) before it is offset — the two orders differ on fractional offsets.
auto tf = kwk::table(kwk::source = ref, kwk::shape {4_c, 3_c});
TTS_EQUAL((tf[ 1.5, 2 ]), 7.f); // flat 1.5*3 + 2 = 6.5 -> 6
TTS_EQUAL(tf[ 2.6 ][ 1 ], 8.f); // row trunc(2.6) = 2, col 1 -> flat 7
TTS_EQUAL((tf[ 2.6, 1 ]), 9.f); // flat 2.6*3 + 1 = 8.8 -> 8

// Round 4x3 : the full pack snaps 2.6 to row 3 while the partial tap still truncates to
// row 2 — the sub-view path has no front gate.
auto tr = kwk::table(kwk::source = ref, kwk::shape {4_c, 3_c}, kwk::continuous = kwk::round);
TTS_EQUAL((tr[ 2.6, 1 ]), 11.f); // round(2.6) = 3 -> (3, 1) -> flat 10
TTS_EQUAL(tr[ 2.6 ][ 1 ], 8.f);  // partial : row trunc(2.6) = 2, col 1 -> flat 7
}
}
;

TTS_CASE("continuous : a named lvalue callable rides the front gate through the setting")
{
  // The kwk::continuous setting accepts any (pos, shape) -> pos callable, lvalue or lambda : it
  // wraps the callable in the continuous_t carrier, which then sits at the front of the
  // collection's pipeline.
  constexpr auto snap = [](auto&& p, auto const&)
  {
    return kwk::__::map_position(KWK_FWD(p),
                                 [](auto&& l) { return static_cast<std::ptrdiff_t>(l); });
  };

  std::array<float, 6> ref = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto                 t = kwk::table(kwk::source = ref, kwk::shape {6_c}, kwk::continuous = snap);

  // The carried callable resolves the read : the leaves truncate toward zero.
  TTS_EQUAL(t[ 5.9 ], 6.f); // trunc(5.9) = 5 -> sixth element
  TTS_EQUAL(t[ 0.5 ], 1.f); // trunc(0.5) = 0

  // The carrier is the front-gate stage of the collection's pipeline.
  using pipe_t = std::decay_t<decltype(t->accessor())>;
  TTS_TYPE_IS(
      pipe_t,
      (kwk::pipeline<kwk::__::continuous_t<std::decay_t<decltype(snap)>>, kwk::__::affine_t>));
};

TTS_CASE("quantizer : extreme values stay inside the config index domain")
{ // The quantization arithmetic runs in the widened signed intermediate, so a real leaf as far
  // out as the index_type bounds still quantizes : the negative half-up round's `-x + 0.5`
  // operand, the floor fold and the ties-to-even split all keep their value in range, and the
  // final narrow is exact. (The pin guards the widened intermediate — round near INT_MIN used
  // to push the narrow cast operand past the bound.)
  TTS_CONSTEXPR_EQUAL(kwk::round(-2147483647.7, kwk::shape {8_c}), std::ptrdiff_t {-2147483648});
  TTS_CONSTEXPR_EQUAL(kwk::round(-2147483648.0, kwk::shape {8_c}), std::ptrdiff_t {-2147483648});
  TTS_CONSTEXPR_EQUAL(kwk::round(2147483647.4, kwk::shape {8_c}), std::ptrdiff_t {2147483647});
  TTS_CONSTEXPR_EQUAL(kwk::floor(-2147483647.7, kwk::shape {8_c}), std::ptrdiff_t {-2147483648});
  TTS_CONSTEXPR_EQUAL(kwk::nearest(-2147483647.5, kwk::shape {8_c}), std::ptrdiff_t {-2147483648});
  // ceil climbs toward +infinity : ceil(-2147483647.7) = -2147483647, the negated floor of the
  // negated leaf (-floor(-(-2147483647.7)) = -floor(2147483647.7) = -2147483647), and a value in
  // the positive integer plateau stays put.
  TTS_CONSTEXPR_EQUAL(kwk::ceil(-2147483647.7, kwk::shape {8_c}), std::ptrdiff_t {-2147483647});
  TTS_CONSTEXPR_EQUAL(kwk::ceil(2147483646.9, kwk::shape {8_c}), std::ptrdiff_t {2147483647});
  TTS_CONSTEXPR_EQUAL(kwk::ceil(2147483647.0, kwk::shape {8_c}), std::ptrdiff_t {2147483647});
};
