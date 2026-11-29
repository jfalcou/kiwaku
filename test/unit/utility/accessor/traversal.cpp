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
#include <utility>

using namespace kwk::literals;

//==================================================================================================
// The parametric traversal sinks (kwk::morton / kwk::hilbert) are stateless callables that read
// the extents from the shape the pipeline threads through and flatten a position through a
// space-filling curve — the morton Z-order interleaves the mixed-radix leaves (the fast axis at
// the least-significant bit group), the hilbert curve is the 2-D Skilling map on a square lattice.
// Both are traversals that never read the stride : the pipeline dispatches them on their own
// role, in the (pos, shape) branch.
//==================================================================================================

// A constexpr domain sweep : enumerate every position of a mixed-radix index domain and check the
// curve maps it bijectively onto [0, Prod) — the code space is exactly the buffer size, so a
// power-of-two-constrained shape fills the code space once.
template<std::size_t Prod, typename M, typename Shape>
constexpr bool is_bijection(M const& m, Shape const& sh)
{
  auto const            dims         = kumi::flatten_all(sh);
  constexpr std::size_t N            = kumi::size_v<std::remove_cvref_t<decltype(dims)>>;

  std::size_t           width[ N ]   = {};
  std::size_t           stratum[ N ] = {};
  stratum[ 0 ]                       = 1;
  [ & ]<std::size_t... I>(std::index_sequence<I...>)
  {
    ((width[ I ] = static_cast<std::size_t>(kumi::get<I>(dims))), ...);
  }(std::make_index_sequence<N> {});
  for(std::size_t d = 1; d != N; ++d) stratum[ d ] = stratum[ d - 1 ] * width[ d - 1 ];

  std::size_t codes[ Prod ] = {};
  auto const  seq           = std::make_index_sequence<N> {};
  auto const  pos_of        = [ & ]<std::size_t... I>(std::index_sequence<I...>, std::size_t n)
  { return kumi::tuple {static_cast<std::ptrdiff_t>((n / stratum[ I ]) % width[ I ])...}; };
  for(std::size_t n = 0; n != Prod; ++n)
  {
    auto const code = m(pos_of(seq, n), sh);
    if(code >= Prod) return false;
    ++codes[ code ];
  }
  for(std::size_t v = 0; v != Prod; ++v)
    if(codes[ v ] != 1) return false;
  return true;
}

TTS_CASE("traversal - morton : the 2-D Z-order goldens")
{// 2x2 : leaves pair up in a single bit group, the fast (column) axis at the low bit — the table
 // `0 1 / 2 3`.
 {constexpr auto sh = kwk::shape {2_c, 2_c};
constexpr auto m = kwk::morton;
TTS_CONSTEXPR_EQUAL(m(kumi::tuple {0, 0}, sh), std::size_t {0});
TTS_CONSTEXPR_EQUAL(m(kumi::tuple {0, 1}, sh), std::size_t {1});
TTS_CONSTEXPR_EQUAL(m(kumi::tuple {1, 0}, sh), std::size_t {2});
TTS_CONSTEXPR_EQUAL(m(kumi::tuple {1, 1}, sh), std::size_t {3});
}

// 4x4 : two bit groups — row leaves:
// `0 1 4 5 / 2 3 6 7 / 8 9 12 13 / 10 11 14 15`.
{
  constexpr auto sh = kwk::shape {4_c, 4_c};
  constexpr auto m  = kwk::morton;
  TTS_CONSTEXPR_EQUAL(m(kumi::tuple {0, 1}, sh), std::size_t {1});
  TTS_CONSTEXPR_EQUAL(m(kumi::tuple {0, 2}, sh), std::size_t {4});
  TTS_CONSTEXPR_EQUAL(m(kumi::tuple {1, 0}, sh), std::size_t {2});
  TTS_CONSTEXPR_EQUAL(m(kumi::tuple {1, 3}, sh), std::size_t {7});
  TTS_CONSTEXPR_EQUAL(m(kumi::tuple {2, 2}, sh), std::size_t {12});
  TTS_CONSTEXPR_EQUAL(m(kumi::tuple {3, 0}, sh), std::size_t {10});
  TTS_CONSTEXPR_EQUAL(m(kumi::tuple {3, 3}, sh), std::size_t {15});
}
}
;

TTS_CASE("traversal - morton : 1-D identity, 3-D cube and nested positions")
{// A single axis has nothing to interleave : the curve is the identity over the extent.
 {constexpr auto sh = kwk::shape {8_c};
constexpr auto m = kwk::morton;
TTS_CONSTEXPR_EQUAL(m(kumi::tuple {0}, sh), std::size_t {0});
TTS_CONSTEXPR_EQUAL(m(kumi::tuple {3}, sh), std::size_t {3});
TTS_CONSTEXPR_EQUAL(m(kumi::tuple {7}, sh), std::size_t {7});
}

// 2x2x2 : three one-bit axes interleave in reverse axis order — code = c0<<2 | c1<<1 | c2.
{
  constexpr auto sh = kwk::shape {2_c, 2_c, 2_c};
  constexpr auto m  = kwk::morton;
  TTS_CONSTEXPR_EQUAL(m(kumi::tuple {0, 0, 0}, sh), std::size_t {0});
  TTS_CONSTEXPR_EQUAL(m(kumi::tuple {0, 0, 1}, sh), std::size_t {1});
  TTS_CONSTEXPR_EQUAL(m(kumi::tuple {0, 1, 1}, sh), std::size_t {3});
  TTS_CONSTEXPR_EQUAL(m(kumi::tuple {1, 1, 1}, sh), std::size_t {7});
}

// A nested position flattens down to its leaves before the interleave.
{
  constexpr auto sh = kwk::shape {2_c, 2_c};
  constexpr auto m  = kwk::morton;
  TTS_CONSTEXPR_EQUAL(m(kumi::tuple {kumi::tuple {0}, kumi::tuple {1}}, sh), std::size_t {1});
}
}
;

TTS_CASE("traversal - morton : mixed-radix bijectivity over the index domain")
{
  // Axes of unequal depth interleave level by level ; the curve still covers [0, Prod) exactly once
  // (the code space is the buffer size). Checked exhaustively for a spread of radix patterns.
  TTS_CONSTEXPR_EQUAL(is_bijection<8>(kwk::morton, kwk::shape {4_c, 2_c}), true);
  TTS_CONSTEXPR_EQUAL(is_bijection<8>(kwk::morton, kwk::shape {2_c, 4_c}), true);
  TTS_CONSTEXPR_EQUAL(is_bijection<16>(kwk::morton, kwk::shape {4_c, 2_c, 2_c}), true);
  TTS_CONSTEXPR_EQUAL(is_bijection<64>(kwk::morton, kwk::shape {8_c, 4_c, 2_c}), true);
};

TTS_CASE("traversal - hilbert : the 2-D Skilling goldens")
{// 2x2 : the curve visits the quadrants 0 3 / 1 2 (row = first leaf, column = last leaf).
 {constexpr auto sh = kwk::shape {2_c, 2_c};
constexpr auto h = kwk::hilbert;
TTS_CONSTEXPR_EQUAL(h(kumi::tuple {0, 0}, sh), std::size_t {0});
TTS_CONSTEXPR_EQUAL(h(kumi::tuple {0, 1}, sh), std::size_t {3});
TTS_CONSTEXPR_EQUAL(h(kumi::tuple {1, 0}, sh), std::size_t {1});
TTS_CONSTEXPR_EQUAL(h(kumi::tuple {1, 1}, sh), std::size_t {2});
}

// 4x4 :
// `0 1 14 15 / 3 2 13 12 / 4 7 8 11 / 5 6 9 10`.
{
  constexpr auto sh = kwk::shape {4_c, 4_c};
  constexpr auto h  = kwk::hilbert;
  TTS_CONSTEXPR_EQUAL(h(kumi::tuple {0, 2}, sh), std::size_t {14});
  TTS_CONSTEXPR_EQUAL(h(kumi::tuple {1, 0}, sh), std::size_t {3});
  TTS_CONSTEXPR_EQUAL(h(kumi::tuple {2, 3}, sh), std::size_t {11});
  TTS_CONSTEXPR_EQUAL(h(kumi::tuple {3, 1}, sh), std::size_t {6});
  TTS_CONSTEXPR_EQUAL(h(kumi::tuple {3, 3}, sh), std::size_t {10});
}

// A 1x1 lattice has no curve : the single leaf is code 0.
{
  constexpr auto sh = kwk::shape {1_c, 1_c};
  constexpr auto h  = kwk::hilbert;
  TTS_CONSTEXPR_EQUAL(h(kumi::tuple {0, 0}, sh), std::size_t {0});
}
}
;

TTS_CASE("traversal : the parametric sinks claim the traversal role with the chain facts")
{
  using m2_t = std::remove_cvref_t<decltype(kwk::morton)>;
  using h2_t = std::remove_cvref_t<decltype(kwk::hilbert)>;

  // Both families are traversals (terminal, unique sinks) and claim the parametric role — the
  // pipeline dispatches them in the (pos, shape) branch, never the (pos, stride) one.
  TTS_EXPECT(kwk::is_traversal_v<m2_t>);
  TTS_EXPECT(kwk::is_parametric_v<m2_t>);
  TTS_EXPECT(kwk::is_traversal_v<h2_t>);
  TTS_EXPECT(kwk::is_parametric_v<h2_t>);

  // The affine sink is a traversal but not a parametric one.
  TTS_EXPECT(kwk::is_traversal_v<kwk::__::affine_t>);
  TTS_EXPECT(!kwk::is_parametric_v<kwk::__::affine_t>);

  // A parametric sink alone is a complete (one-sink) pipeline : the facts line up.
  using pipe_t = decltype(kwk::pipeline {kwk::morton});
  TTS_CONSTEXPR_EQUAL(pipe_t::sink_count, std::size_t {1});
  TTS_EXPECT(pipe_t::sink_is_last);

  // The sink is its own value : the maybe monad (the bag's traversal getter) reads this identity.
  TTS_TYPE_IS(m2_t::element_type, m2_t);
  TTS_TYPE_IS(h2_t::element_type, h2_t);

  // The sinks hold no shape : they are stateless bytes.
  TTS_CONSTEXPR_EQUAL(sizeof(m2_t), std::size_t {1});
  TTS_CONSTEXPR_EQUAL(sizeof(h2_t), std::size_t {1});
};

TTS_CASE("traversal - morton : a non power-of-two extent escapes the curve and is rejected")
{// The curve bijects the index domain onto [0, size) only for power-of-two extents : a wider
 // extent interleaves a bit the lattice cannot hold and its codes escape the buffer. The
 // extents are the sink's own contract — checked inside the sink, static and dynamic alike.
 {constexpr auto sh = kwk::shape {3_c, 3_c};
TTS_THROW(kwk::morton(kumi::tuple {1, 1}, sh), char const*);
}
{
  constexpr auto sh = kwk::shape {4_c, 6_c};
  TTS_THROW(kwk::morton(kumi::tuple {1, 1}, sh), char const*);
}
{
  auto sh = kwk::shape(4, 6); // dynamic extents
  TTS_THROW(kwk::morton(kumi::tuple {1, 1}, sh), char const*);
}
{
  // {0, 1} : the sum of the axis bits is 64 + 0, inside a flat offset — only the extent-0
  // rejection (0 is not a power of two) can fire.
  auto sh = kwk::shape(0, 1);
  TTS_THROW(kwk::morton(kumi::tuple {1, 1}, sh), char const*);
}
}
;

TTS_CASE("traversal - hilbert : a non-square or non power-of-two lattice is rejected")
{ // The Skilling curve covers exactly the 2^order x 2^order lattice : a non-square or non
  // power-of-two lattice leaves codes outside the buffer (or re-uses cells). Checked inside
  // the sink, static and dynamic extents alike.
  TTS_THROW(kwk::hilbert(kumi::tuple {1, 1}, kwk::shape {2_c, 4_c}), char const*); // non-square
  TTS_THROW(kwk::hilbert(kumi::tuple {1, 1}, kwk::shape {3_c, 3_c}), char const*); // non POT
  {
    auto sh = kwk::shape(3, 3); // dynamic extents
    TTS_THROW(kwk::hilbert(kumi::tuple {1, 1}, sh), char const*);
  }
  TTS_THROW(kwk::hilbert(kumi::tuple {0, 0}, kwk::shape(0, 0)), char const*); // empty lattice
};

TTS_CASE("traversal - morton : a code space wider than a flat offset is rejected")
{ // The code space is the sum of the axis bits : {2^32, 2^32, 2} owns 65 of them, its codes are
  // no flat offset can name, so the sink reports the shape.
  auto sh = kwk::shape(std::size_t {1} << 32, std::size_t {1} << 32, std::size_t {2});
  TTS_THROW(kwk::morton(kumi::tuple {0, 0, 0}, sh), char const*);
};

TTS_CASE("traversal - hilbert : a code space wider than a flat offset is rejected")
{ // The code space is 2^(2 * order) cells : a side above 2^32 needs more than 64 code bits, no
  // flat offset can name the curve, so the sink reports the shape.
  auto sh = kwk::shape(std::size_t {1} << 33, std::size_t {1} << 33);
  TTS_THROW(kwk::hilbert(kumi::tuple {0, 0}, sh), char const*);
};

TTS_CASE("traversal - morton : extent 1 is a power of two and contributes no bit")
{// 1 = 2^0 : the axis owns no level, the curve is the identity over the surviving axis.
 {constexpr auto sh = kwk::shape {1_c, 4_c};
TTS_CONSTEXPR_EQUAL(kwk::morton(kumi::tuple {0, 0}, sh), std::size_t {0});
TTS_CONSTEXPR_EQUAL(kwk::morton(kumi::tuple {0, 3}, sh), std::size_t {3});
}

// A 1 in the middle : the interleave skips the empty axis.
{
  constexpr auto sh = kwk::shape {2_c, 1_c, 2_c};
  TTS_CONSTEXPR_EQUAL(kwk::morton(kumi::tuple {0, 0, 1}, sh), std::size_t {1});
  TTS_CONSTEXPR_EQUAL(kwk::morton(kumi::tuple {1, 0, 0}, sh), std::size_t {2});
}
}
;

TTS_CASE("traversal : the parametric sinks report a bad shape and are not nothrow")
{
  using m2_t = std::remove_cvref_t<decltype(kwk::morton)>;
  using h2_t = std::remove_cvref_t<decltype(kwk::hilbert)>;

  // The extent check reports through KWK_ERROR : the read path must carry the throw.
  constexpr bool m_reports =
      !std::is_nothrow_invocable_v<m2_t, kumi::tuple<int, int>, kwk::shape<4_c, 4_c> const&>;
  constexpr bool h_reports =
      !std::is_nothrow_invocable_v<h2_t, kumi::tuple<int, int>, kwk::shape<4_c, 4_c> const&>;
  TTS_EXPECT(m_reports);
  TTS_EXPECT(h_reports);
};

TTS_CASE("traversal : the collection path is conditionally nothrow on the carried sink")
{
  std::array<float, 16> ref {};
  for(std::size_t k = 0; k != 16; ++k) ref[ k ] = static_cast<float>(k + 1);

  // All path functions (the read / tuple / write / slicer `operator[]`, set, resolve_index,
  // resolve) share the same condition : nothrow unless the carried sink is parametric or a
  // carried terminal (the generator, the finder) throws — the terminal terms are pinned in their
  // own case below. The readable overloads carry the condition visibly : the noexcept operator
  // reads the specification without evaluating the path.
  //
  // The default affine sink never throws : the read path keeps its nothrow contract.
  {
    auto           a             = kwk::table(kwk::source = ref, kwk::shape {4_c, 4_c});
    constexpr bool read_nothrow  = noexcept(a[ 1, 2 ]);
    constexpr bool tuple_nothrow = noexcept(a[ kumi::tuple {1, 2} ]);
    TTS_EXPECT(read_nothrow);
    TTS_EXPECT(tuple_nothrow);
  }

  // A parametric sink reports a shape its curve does not cover : the path drops the guarantee.
  {
    auto m = kwk::table(kwk::source = ref, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);
    constexpr bool read_nothrow  = noexcept(m[ 1, 2 ]);
    constexpr bool tuple_nothrow = noexcept(m[ kumi::tuple {1, 2} ]);
    TTS_EXPECT(!read_nothrow);
    TTS_EXPECT(!tuple_nothrow);
  }
};

TTS_CASE("traversal : a throwing carried terminal drops the collection path's nothrow guarantee")
{
  // The read path invokes the terminals a collection carries : the packed callable on a
  // function-backed space, the finder on an associative one. Their own throwability is part of
  // the path's contract — a throwing terminal must drop the guarantee, a nothrow one keeps it.
  constexpr auto throwing = [](auto n)
  {
    throw std::runtime_error("callable");
    return static_cast<int>(n);
  };
  constexpr auto steady = [](auto n) noexcept { return static_cast<int>(n); };

  {
    auto t = kwk::generator(throwing, kwk::shape {4_c});
    TTS_EXPECT(!noexcept(t[ 0 ]));
  }
  {
    auto t = kwk::generator(steady, kwk::shape {4_c});
    TTS_EXPECT(noexcept(t[ 0 ]));
  }

  // The built-in lookup resolves noexcept : an associative space keeps the guarantee. A custom
  // strategy with a throwing resolve drops it.
  struct throwing_lookup
  {
    using key_type   = int;
    using index_type = std::size_t;

    static constexpr auto name() noexcept { return kumi::str {"throwing_lookup"}; }

    std::size_t           resolve(int) const { throw std::runtime_error("finder"); }
  };

  std::array<float, 4> src  = {1.f, 2.f, 3.f, 4.f};
  std::array<int, 4>   keys = {10, 20, 30, 40};

  {
    auto t = kwk::table(kwk::source   = src,
                        kwk::of_shape = kwk::shape {4_c},
                        kwk::finder   = kwk::associative(keys, std::size_t {0}));
    TTS_EXPECT(noexcept(t[ 10 ]));
  }
  {
    auto t = kwk::table(kwk::source   = src,
                        kwk::of_shape = kwk::shape {4_c},
                        kwk::finder   = kwk::__::associative_option<throwing_lookup> {});
    TTS_EXPECT(!noexcept(t[ 10 ]));
  }
};

TTS_CASE("traversal : the pipeline resolves through the sink and ignores the stride")
{// The morton pipeline : the sink reads the curve from the (irrelevant) shape, the stride is
 // never consulted — two different strides yield the same code.
 {constexpr auto p = kwk::pipeline {kwk::morton};
TTS_CONSTEXPR_EQUAL(p.resolve(kumi::tuple {0, 0}, kwk::shape {2_c, 2_c}, kwk::stride {1_c, 2_c}),
                    std::size_t {0});
TTS_CONSTEXPR_EQUAL(p.resolve(kumi::tuple {0, 1}, kwk::shape {2_c, 2_c}, kwk::stride {1_c, 2_c}),
                    std::size_t {1});
TTS_CONSTEXPR_EQUAL(p.resolve(kumi::tuple {1, 0}, kwk::shape {2_c, 2_c}, kwk::stride {2_c, 4_c}),
                    std::size_t {2});
TTS_CONSTEXPR_EQUAL(p.resolve(kumi::tuple {1, 1}, kwk::shape {2_c, 2_c}, kwk::stride {2_c, 4_c}),
                    std::size_t {3});
}

// The hilbert pipeline reads the same way.
{
  constexpr auto p = kwk::pipeline {kwk::hilbert};
  TTS_CONSTEXPR_EQUAL(p.resolve(kumi::tuple {0, 1}, kwk::shape {2_c, 2_c}, kwk::stride {1_c, 2_c}),
                      std::size_t {3});
  TTS_CONSTEXPR_EQUAL(p.resolve(kumi::tuple {1, 0}, kwk::shape {2_c, 2_c}, kwk::stride {2_c, 4_c}),
                      std::size_t {1});
}
}
;

TTS_CASE("traversal : the affine sink folds flat offsets past the 32-bit size domain")
{ // A far position against a large stride : `49999 * 50000 + 49999 * 1 = 2499999999` exceeds
  // INT32_MAX. The sink widens every leaf to `position_type` before the kumi fold — no per-term
  // `index * stride` product runs in the 32-bit size domain, so the flat element offset stays
  // exact (a run of `2,499,999,999` elements reads through without wrapping).
  TTS_CONSTEXPR_EQUAL(kwk::__::affine_t {}(kumi::tuple {49999, 49999}, kwk::stride {50000_c, 1_c}),
                      std::size_t {2499999999});

  // A REAL leaf keeps its fractional value INSIDE the fold (a truncating widen would read
  // `1 * 3 + 2 = 5`) : the whole sum is one expression, `1.5 * 3 + 2 * 1 = 6.5`, and truncates
  // once — when the pipeline's final cast lands it in the element-count domain, to 6.
  TTS_CONSTEXPR_EQUAL(kwk::__::affine_t {}(kumi::tuple {1.5, 2}, kwk::stride {3_c, 1_c}), 6.5);
  TTS_CONSTEXPR_EQUAL(
      static_cast<std::size_t>(kwk::__::affine_t {}(kumi::tuple {1.5, 2}, kwk::stride {3_c, 1_c})),
      std::size_t {6});
};

TTS_CASE("traversal : a morton table reads along the Z-order")
{
  std::array<float, 4> ref = {1.f, 2.f, 3.f, 4.f};
  auto t = kwk::table(kwk::source = ref, kwk::shape {2_c, 2_c}, kwk::traversal = kwk::morton);
  TTS_EQUAL((t[ 0, 0 ]), 1.f);
  TTS_EQUAL((t[ 0, 1 ]), 2.f);
  TTS_EQUAL((t[ 1, 0 ]), 3.f);
  TTS_EQUAL((t[ 1, 1 ]), 4.f);
};

//==================================================================================================
// The end-to-end combinations : the parametric sinks read the collection's shape, the
// continuous front gate composes in front of them, and the finite-space / partial-index
// truncations apply on top.
//==================================================================================================

TTS_CASE("traversal - hilbert : a 4x4 table reads the full Skilling curve")
{
  // ref[k] = k + 1 : every cell is read through its curve position, so the whole 4x4 layout is
  // pinned end to end (the standalone goldens above cover it stage-level).
  std::array<float, 16> ref {};
  for(std::size_t k = 0; k != 16; ++k) ref[ k ] = static_cast<float>(k + 1);

  auto t = kwk::table(kwk::source = ref, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::hilbert);

  // `0 1 14 15 / 3 2 13 12 / 4 7 8 11 / 5 6 9 10`.
  TTS_EQUAL((t[ 0, 0 ]), 1.f);
  TTS_EQUAL((t[ 0, 1 ]), 2.f);
  TTS_EQUAL((t[ 0, 2 ]), 15.f);
  TTS_EQUAL((t[ 0, 3 ]), 16.f);
  TTS_EQUAL((t[ 1, 0 ]), 4.f);
  TTS_EQUAL((t[ 1, 1 ]), 3.f);
  TTS_EQUAL((t[ 1, 2 ]), 14.f);
  TTS_EQUAL((t[ 1, 3 ]), 13.f);
  TTS_EQUAL((t[ 2, 0 ]), 5.f);
  TTS_EQUAL((t[ 2, 1 ]), 8.f);
  TTS_EQUAL((t[ 2, 2 ]), 9.f);
  TTS_EQUAL((t[ 2, 3 ]), 12.f);
  TTS_EQUAL((t[ 3, 0 ]), 6.f);
  TTS_EQUAL((t[ 3, 1 ]), 7.f);
  TTS_EQUAL((t[ 3, 2 ]), 10.f);
  TTS_EQUAL((t[ 3, 3 ]), 11.f);
};

TTS_CASE("traversal - hilbert : the continuous front gate snaps before the curve")
{
  // The front gate composes in front of the parametric sink : the real tap snaps onto the
  // lattice (ties to even), then the curve flattens the snapped point.
  std::array<float, 4> ref = {1.f, 2.f, 3.f, 4.f};
  auto                 th  = kwk::table(kwk::source = ref,
                                        kwk::shape {2_c, 2_c},
                                        kwk::traversal  = kwk::hilbert,
                                        kwk::continuous = kwk::nearest);

  // The 2x2 Skilling quadrants : (0,0) -> 0, (0,1) -> 3, (1,0) -> 1, (1,1) -> 2.
  TTS_EQUAL((th[ 0.3, 0.3 ]), 1.f); // snaps to (0, 0)
  TTS_EQUAL((th[ 0.3, 1.2 ]), 4.f); // snaps to (0, 1)
  TTS_EQUAL((th[ 1.2, 0.3 ]), 2.f); // snaps to (1, 0)
  TTS_EQUAL((th[ 1.2, 1.2 ]), 3.f); // snaps to (1, 1)
  TTS_EQUAL((th[ 0.5, 0.5 ]), 1.f); // tie to even : (0, 0)
  TTS_EQUAL((th[ 0.5, 1.4 ]), 4.f); // ties on the row, interior on the column : (0, 1)
};

TTS_CASE("traversal - morton : mixed packs and finite taps")
{
  // 4x4 morton table, ref[k] = k + 1 : the code of (i, j) is the interleave with the fast (column)
  // axis at the least-significant bit group — (1,0) is code 2, (0,1) code 1, (2,1) code 9.
  std::array<float, 16> ref {};
  for(std::size_t k = 0; k != 16; ++k) ref[ k ] = static_cast<float>(k + 1);

  auto tm = kwk::table(kwk::source = ref, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);

  // A mixed (integral, real) pack truncates only the real leaf (the finite space) before the
  // curve sees it.
  TTS_EQUAL((tm[ 1, 0.2 ]), 3.f);   // (1, 0) -> code 2
  TTS_EQUAL((tm[ 1.4, 0.2 ]), 3.f); // truncates to (1, 0) -> code 2
  TTS_EQUAL((tm[ 0, 2 ]), 5.f);     // integral reads flow through untouched
};

TTS_CASE("traversal : a finite tap truncates before the sink, a gate snaps")
{
  // Without a continuous gate the real leaves truncate toward zero per leaf (the finite space)
  // before the sink flattens the point; with a gate, the tap snaps (ties to even) and lands on
  // the snapped cell.
  std::array<float, 16> ref {};
  for(std::size_t k = 0; k != 16; ++k) ref[ k ] = static_cast<float>(k + 1);

  // morton 4x4 : trunc(0.6, 1.4) = (0, 1) -> code 1.
  {
    auto tm = kwk::table(kwk::source = ref, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);
    TTS_EQUAL((tm[ 0.6, 1.4 ]), 2.f);
  }

  // hilbert 4x4 : trunc(1.4, 0.2) = (1, 0) -> code 3.
  {
    auto th = kwk::table(kwk::source = ref, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::hilbert);
    TTS_EQUAL((th[ 1.4, 0.2 ]), 4.f);
  }

  // With the nearest gate the tap (1.6, 0.6) snaps to (2, 1) -> morton code 9.
  auto tg = kwk::table(kwk::source = ref,
                       kwk::shape {4_c, 4_c},
                       kwk::traversal  = kwk::morton,
                       kwk::continuous = kwk::nearest);
  TTS_EQUAL((tg[ 1.6, 0.6 ]), 10.f); // snaps to (2, 1) -> code 9
};

TTS_CASE("traversal : a parametric table cannot be sliced")
{ // The sub-view re-bases the curve into a row-major block and re-runs it over the sub-shape —
  // the curve over the sub-shape is not the parent's curve restricted to the slice, so the
  // slicing is refused at the type level (a field view keeps the full shape and stays sound).
  std::array<float, 16> ref {};
  for(std::size_t k = 0; k != 16; ++k) ref[ k ] = static_cast<float>(k + 1);

  auto t = kwk::table(kwk::source = ref, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);

  // A partial tap builds a sub-view : refused for a parametric table.
  TTS_EXPECT_NOT_COMPILES(t, { t[ 1 ]; });
  TTS_EXPECT_NOT_COMPILES(t, { t[ 1.4 ]; });

  // An explicit slicer builds a sub-view the same way : refused.
  TTS_EXPECT_NOT_COMPILES(t, { (t[ kwk::slicer {1, 2, 1}, kwk::slicer {0, 4, 1} ]); });
};

TTS_CASE("traversal : a parametric product table cannot be populated")
{ // The product fill writes each leaf through the bundle's (standard) per-leaf address, but the
  // parametric read takes the curve — the two orderings disagree per leaf, so the population is
  // refused : a parametric product collection borrows curve-ordered fibers.
  TTS_THROW((kwk::table(
                {
                    {1, 2, 3, 4},
                    {5, 6, 7, 8}
  },
                kwk::shape {4_c},
                kwk::as<kumi::tuple<int, int>>(),
                kwk::traversal = kwk::morton)),
            char const*);
};

TTS_CASE("traversal : a uniform parametric table keeps the storage-order source semantics")
{ // The uniform fill is a flat copy : the source is read in storage (curve)
  // order — t[i, j] = src[morton(i, j)] — the established kwk::table contract, kept by the
  // product-only population refusal.
  auto t = kwk::table(
      {
          { 1,  2,  3,  4},
          { 5,  6,  7,  8},
          { 9, 10, 11, 12},
          {13, 14, 15, 16}
  },
      kwk::shape {4_c, 4_c},
      kwk::traversal = kwk::morton);
  TTS_EQUAL((t[ 1, 0 ]), 3); // code of (1, 0) is 2 : the flat list is read in storage order
  TTS_EQUAL((t[ 0, 2 ]), 5); // code of (0, 2) is 4
};

TTS_CASE("traversal : a field view of a parametric product table stays sound")
{ // The slicing refusal exempts field views : get<I> keeps the full shape and the carried
  // accessor, so each field fiber is still addressed at the parent's curve code.
  using K = kumi::tuple<int, int>;
  K pp[ 16 ];
  for(std::size_t k = 0; k != 16; ++k)
    pp[ k ] = kumi::tuple {static_cast<int>(k + 1), static_cast<int>(100 + k)};

  // A borrowed product view over the records : the population refusal targets a FRESH region
  // only, so the curve-ordered records are read straight from the source.
  auto t = kwk::view(kwk::source = pp,
                     kwk::shape {4_c, 4_c},
                     kwk::storage_order = kwk::column_major_order,
                     kwk::traversal     = kwk::morton);
  // The column-major flat index of (0, 2) is 8 : the curve code is 4.
  TTS_EQUAL((kwk::get<0>(t)[ 0, 2 ]), 5);
  TTS_EQUAL((kwk::get<0>(t)[ 1, 0 ]), 3);
  TTS_EQUAL((kwk::get<1>(t)[ 2, 1 ]), 109);
};

TTS_CASE("traversal : a field view of a parametric product table over a nested shape stays sound")
{ // The morton sink reads the extents from the shape the pipeline threads — the collection's own,
  // whatever its nesting — and flattens the position before interleaving, so the curve over a
  // nested shape is the Z-order of its FLAT axes (fast axis at the least-significant bit group).
  // The field view keeps the full shape and the carried accessor, so each field fiber is still
  // addressed at the parent's curve code — over the record run the borrowed array is stored in
  // (column-major), the curve-ordered record itself, independently of the shape's nesting.
  using K = kumi::tuple<int, int>;
  using S = kwk::shape_t<kwk::shape(2_c, kwk::shape(2_c))>; // the only extent is the group {2, {2}}
  K pp[ 4 ];
  for(std::size_t k = 0; k != 4; ++k)
    pp[ k ] = kumi::tuple {static_cast<int>(k + 1), static_cast<int>(100 + k)};

  // Four flat axes [i0, i1], one bit each : code(i0, i1) = (i0 << 1) | i1. The view borrows the
  // curve-ordered records : pp[ code(i0, i1) ]. Each field view is one leaf of that record,
  // addressed at the parent's curve code.
  auto t = kwk::view(kwk::source        = pp,
                     kwk::of_shape      = S {},
                     kwk::storage_order = kwk::column_major_order,
                     kwk::traversal     = kwk::morton);
  TTS_EQUAL((kwk::get<0>(t)[ 0, 0 ]), 1);   // code 0
  TTS_EQUAL((kwk::get<0>(t)[ 0, 1 ]), 2);   // code 1
  TTS_EQUAL((kwk::get<0>(t)[ 1, 0 ]), 3);   // code 2
  TTS_EQUAL((kwk::get<1>(t)[ 1, 0 ]), 102); // leaf 1 of code 2
  TTS_EQUAL((kwk::get<1>(t)[ 1, 1 ]), 103); // leaf 1 of code 3

  // A second outer extent : four flat axes [i0, i1, t0, t1], one bit each : code = (i0 << 3) |
  // (i1 << 2) | (t0 << 1) | t1 — the inner group's axes interleave at the same levels as a flat
  // shape's would.
  K q[ 16 ];
  for(std::size_t k = 0; k != 16; ++k)
    q[ k ] = kumi::tuple {static_cast<int>(k + 1), static_cast<int>(100 + k)};
  auto shp2 = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, kwk::shape {2_c}}
  };
  auto u = kwk::view(kwk::source        = q,
                     kwk::of_shape      = shp2,
                     kwk::storage_order = kwk::column_major_order,
                     kwk::traversal     = kwk::morton);
  TTS_EQUAL((kwk::get<0>(u)[ 0, 1, 0, 0 ]), 5);  // code 4
  TTS_EQUAL((kwk::get<0>(u)[ 0, 1, 1, 1 ]), 8);  // code 7
  TTS_EQUAL((kwk::get<0>(u)[ 1, 0, 1, 1 ]), 12); // code 11
  TTS_EQUAL((kwk::get<0>(u)[ 1, 1, 1, 0 ]), 15); // code 14
  TTS_EQUAL((kwk::get<1>(u)[ 0, 1, 0, 0 ]), 104);

  // The slicing refusal still applies to a parametric product space over a nested shape : the
  // curve over the sub-shape is not the parent's curve restricted to the slice.
  TTS_EXPECT_NOT_COMPILES(u, { u[ 0 ]; });
};
