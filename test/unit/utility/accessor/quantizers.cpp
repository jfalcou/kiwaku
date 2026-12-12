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
#include <stdexcept>
#include <type_traits>

using namespace kwk::literals;

//==================================================================================================
// Quantizers : continuous front gates, each with a distinct ties policy.
//==================================================================================================

// Per-axis shape/stride reads route through the shape's own get<>.
constexpr auto len = [](auto&& s, auto i)
{ return static_cast<std::ptrdiff_t>(get<i.value>(KIWAKU_FWD(s))); };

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

{
  constexpr auto r = kwk::round(kumi::tuple {0.49999997f, -0.49999997f}, kwk::shape {8_c, 8_c});
  TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(r)), std::ptrdiff_t {0});
  TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<1>(r)), std::ptrdiff_t {0});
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
    return kwk::__::map_position(KIWAKU_FWD(p),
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
        return kwk::__::map_position(KIWAKU_FWD(p),
                                     [](auto&& l) { return static_cast<std::ptrdiff_t>(l); });
      });
  TTS_EQUAL((t[ 2.9 ]), 3.f);  // truncation toward zero
  TTS_EQUAL((t[ -2.9 ]), 1.f); // -2.9 -> -2 -> clamp -> 0
}
}
;

//==================================================================================================
//==================================================================================================

TTS_CASE("quantizer : nearest snaps a 2-D tap end to end")
{
  std::array<float, 9> ref = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f, 8.f, 9.f};
  auto t = kwk::table(kwk::source = ref, kwk::shape {3_c, 3_c}, kwk::continuous = kwk::nearest);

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
{// The mirror tap pins the quantize-then-project order.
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
}
;

TTS_CASE("quantizer : a floating index compiles with a continuous stage only")
{
  std::array<float, 12> ref {};
  for(std::size_t k = 0; k != 12; ++k) ref[ k ] = static_cast<float>(k + 1);

  auto tf = kwk::table(kwk::source = ref, kwk::shape {4_c, 3_c});
  TTS_EXPECT_COMPILES(tf, { (tf[ 2, 1 ]); });
  TTS_EXPECT_NOT_COMPILES(tf, { (tf[ 2.6, 1.0 ]); });
  TTS_EXPECT_NOT_COMPILES(tf, { (tf[ 2, 1.0 ]); });
  TTS_EXPECT_NOT_COMPILES(tf, { tf[ 2.6 ]; });
  TTS_EXPECT_NOT_COMPILES(tf, { (tf[ kumi::tuple {2.0, 1.0} ]); });

  auto const chain = tf->accessor();
  TTS_EXPECT_COMPILES(
      chain, { chain.resolve(kumi::tuple {2, 1}, kwk::shape {4_c, 3_c}, kwk::stride {3_c, 1_c}); });
  TTS_EXPECT_NOT_COMPILES(chain, {
    chain.resolve(kumi::tuple {2.6, 1.0}, kwk::shape {4_c, 3_c}, kwk::stride {3_c, 1_c});
  });

  auto tc = kwk::table(kwk::source = ref, kwk::shape {4_c, 3_c}, kwk::boundary = kwk::clamp);
  TTS_EXPECT_NOT_COMPILES(tc, { (tc[ -0.5, 1 ]); });

  auto tr = kwk::table(kwk::source = ref, kwk::shape {4_c, 3_c}, kwk::continuous = kwk::round);
  TTS_EQUAL((tr[ 2.6, 1 ]), 11.f);
  TTS_EQUAL((tr[ kumi::tuple {2.6, 1.0} ]), 11.f);
};

TTS_CASE("quantizer : a partial index selects the row that the full index reads")
{
  std::array<float, 12> ref {};
  for(std::size_t k = 0; k != 12; ++k) ref[ k ] = static_cast<float>(k + 1);

  auto tr = kwk::table(kwk::source = ref, kwk::shape {4_c, 3_c}, kwk::continuous = kwk::round);
  TTS_EQUAL(tr[ 2.6 ][ 1 ], (tr[ 2.6, 1 ]));
  TTS_EQUAL(tr[ 2.6 ][ 0.7 ], (tr[ 2.6, 0.7 ]));
  TTS_EQUAL(tr[ 0.4 ][ 2 ], (tr[ 0.4, 2 ]));

  auto const same = [ & ](auto boundary, auto gate, double row)
  {
    auto t = kwk::table(
        kwk::source = ref, kwk::shape {4_c, 3_c}, kwk::boundary = boundary, kwk::continuous = gate);
    TTS_EQUAL(t[ row ][ 1 ], (t[ row, 1 ]));
  };
  same(kwk::clamp, kwk::round, 3.6);
  same(kwk::clamp, kwk::floor, -0.5);
  same(kwk::wrap, kwk::ceil, 3.2);
  same(kwk::mirror, kwk::nearest, -1.4);

  auto tb = kwk::table(kwk::source = ref,
                       kwk::shape {4_c, 3_c},
                       kwk::base_index = kumi::index<1>,
                       kwk::boundary   = kwk::clamp,
                       kwk::continuous = kwk::round);
  TTS_EQUAL(tb[ 4.6 ][ 2 ], (tb[ 4.6, 2 ]));
  TTS_EQUAL(tb[ 1.2 ][ 1 ], 1.f);
};

TTS_CASE("boundary : a partial index past the extent selects the row that the full index reads")
{
  std::array<float, 12> ref {};
  for(std::size_t k = 0; k != 12; ++k) ref[ k ] = static_cast<float>(k + 1);

  auto tc = kwk::table(kwk::source = ref, kwk::shape {4_c, 3_c}, kwk::boundary = kwk::clamp);
  TTS_EQUAL(tc[ 4 ][ 1 ], 11.f);
  TTS_EQUAL(tc[ -1 ][ 1 ], 2.f);

  auto tw = kwk::table(kwk::source = ref, kwk::shape {4_c, 3_c}, kwk::boundary = kwk::wrap);
  TTS_EQUAL(tw[ 5 ][ 1 ], 5.f);

  auto vh = kwk::view(kwk::source = ref.data(), kwk::shape {4_c, 3_c}, kwk::extend<1, 2>);
  TTS_EXPECT_COMPILES(vh, { vh[ 1 ]; });
};

TTS_CASE("continuous : a throwing gate drops the nothrow guarantee of both indexes")
{
  std::array<float, 12> ref {};
  auto const            gate = [](auto&& p, auto const&)
  {
    return kwk::__::map_position(KIWAKU_FWD(p),
                                 [](auto leaf)
                                 {
                                   if(leaf > 2) throw std::runtime_error("gate");
                                   return static_cast<std::ptrdiff_t>(leaf);
                                 });
  };
  auto t = kwk::table(kwk::source = ref, kwk::shape {4_c, 3_c}, kwk::continuous = gate);
  TTS_EXPECT_NOT(noexcept(t[ 1.0, 1 ]));
  TTS_EXPECT_NOT(noexcept(t[ 1.0 ]));
  TTS_THROW((static_cast<void>(t[ 3.0 ])), std::runtime_error);

  auto tr = kwk::table(kwk::source = ref, kwk::shape {4_c, 3_c}, kwk::continuous = kwk::round);
  TTS_EXPECT(noexcept(tr[ 1.0, 1 ]));
};

TTS_CASE("quantizer : the position keeps its nesting through the stages")
{
  constexpr auto shp = kwk::shape<kwk::shape<2, 3> {}> {};
  constexpr auto str = kwk::stride<kwk::stride<3, 1> {}> {};
  using nested_t     = kumi::tuple<kumi::tuple<double, double>>;
  auto const chain   = kwk::floor | kwk::clamp | kwk::affine;
  TTS_EQUAL(chain.resolve(
                nested_t {
                    kumi::tuple {1.2, 7.9}
  },
                shp,
                str),
            std::size_t {5});
};

TTS_CASE("quantizer : a floating key of a finder needs no continuous stage")
{
  std::array<float, 4>  ref  = {1.f, 2.f, 3.f, 4.f};
  std::array<double, 4> keys = {0.5, 1.5, 2.5, 3.5};

  auto                  t    = kwk::table(kwk::source   = ref,
                                          kwk::of_shape = kwk::shape {4_c},
                                          kwk::finder   = kwk::associative(keys, std::size_t {0}));
  TTS_EQUAL(t[ 2.5 ], 3.f);
};

TTS_CASE("continuous : a named lvalue callable rides the front gate through the setting")
{
  constexpr auto snap = [](auto&& p, auto const&)
  {
    return kwk::__::map_position(KIWAKU_FWD(p),
                                 [](auto&& l) { return static_cast<std::ptrdiff_t>(l); });
  };

  std::array<float, 6> ref = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto                 t = kwk::table(kwk::source = ref, kwk::shape {6_c}, kwk::continuous = snap);

  TTS_EQUAL(t[ 5.9 ], 6.f); // trunc(5.9) = 5 -> sixth element
  TTS_EQUAL(t[ 0.5 ], 1.f); // trunc(0.5) = 0

  using pipe_t = std::decay_t<decltype(t->accessor())>;
  TTS_TYPE_IS(
      pipe_t,
      (kwk::pipeline<kwk::__::continuous_t<std::decay_t<decltype(snap)>>, kwk::__::affine_t>));
};

TTS_CASE("quantizer : extreme values stay inside the config index domain")
{ // The arithmetic runs in the widened signed intermediate : the pin guards the narrow cast.
  TTS_CONSTEXPR_EQUAL(kwk::round(-2147483647.7, kwk::shape {8_c}), std::ptrdiff_t {-2147483648});
  TTS_CONSTEXPR_EQUAL(kwk::round(-2147483648.0, kwk::shape {8_c}), std::ptrdiff_t {-2147483648});
  TTS_CONSTEXPR_EQUAL(kwk::round(2147483647.4, kwk::shape {8_c}), std::ptrdiff_t {2147483647});
  TTS_CONSTEXPR_EQUAL(kwk::floor(-2147483647.7, kwk::shape {8_c}), std::ptrdiff_t {-2147483648});
  TTS_CONSTEXPR_EQUAL(kwk::nearest(-2147483647.5, kwk::shape {8_c}), std::ptrdiff_t {-2147483648});
  TTS_CONSTEXPR_EQUAL(kwk::ceil(-2147483647.7, kwk::shape {8_c}), std::ptrdiff_t {-2147483647});
  TTS_CONSTEXPR_EQUAL(kwk::ceil(2147483646.9, kwk::shape {8_c}), std::ptrdiff_t {2147483647});
  TTS_CONSTEXPR_EQUAL(kwk::ceil(2147483647.0, kwk::shape {8_c}), std::ptrdiff_t {2147483647});
};
