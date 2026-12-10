//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

#include <array>
#include <cstddef>

//==================================================================================================
// The builder's component pack : every space the builder assembles is one `kwk::collection{...}`
// over the slot order (storage, layout, bundle, axes, accessor, finder, callable, kind, order) ;
// a component the space does not carry is left out of the pack (never stored as a marker) — the
// folded storage order always is carried (the last member).
//
// These cases pin the shape itself : the component count, for each of the four reachable
// combinations of the finder, callable and storage slots. The behavioral corners of the first
// three (which members resolve through which slot) are pinned by the factory suites —
// `->storage()` / `->generator()` presence per backend, the indexable / associative concepts ;
// the composed combination is pinned here, as the only coverage of that space (its composed
// read, its concept classification, the finder's miss fallback).
//==================================================================================================

// The component count of a builder-assembled pack, read back through the collection's own
// component parameters.
template<typename... Opts>
constexpr std::size_t pack_count(kwk::collection<Opts...> const&) noexcept
{
  return sizeof...(Opts);
}

TTS_CASE("Builder : an indexable view packs the components it carries")
{
  using namespace kwk::literals;
  int  ref[ 4 ] = {1, 2, 3, 4};
  auto v        = kwk::view(kwk::source = ref, kwk::of_shape = kwk::shape {4_c});
  // layout, bundle, axes, accessor, storage, kind, order — no finder, no callable.
  TTS_CONSTEXPR_EQUAL(pack_count(v), 7u);
};

TTS_CASE("Builder : a function-backed generator packs the components it carries")
{
  using namespace kwk::literals;
  auto g = kwk::generator([](auto i) { return static_cast<int>(i); }, kwk::shape {4_c});
  // layout, bundle, axes, accessor, callable, kind, order — no storage (function-backed), no
  // finder.
  TTS_CONSTEXPR_EQUAL(pack_count(g), 7u);
};

TTS_CASE("Builder : an associative table packs the components it carries")
{
  using namespace kwk::literals;
  std::array<int, 4>         ref  = {1, 2, 3, 4};
  std::array<std::size_t, 4> keys = {10, 20, 30, 40};
  auto                       a    = kwk::table(
      kwk::source = ref, kwk::of_shape = kwk::shape {4_c}, kwk::finder = kwk::associative(keys, 0));
  // layout, bundle, axes, accessor, storage, finder, kind, order — no callable (memory-backed).
  TTS_CONSTEXPR_EQUAL(pack_count(a), 8u);
};

TTS_CASE("Builder : an associative function-backed space composes finder and callable")
{
  using namespace kwk::literals;
  std::array<std::size_t, 4> keys = {10, 20, 30, 40};
  // The space names both a finder (the addressing) and a callable (the value sink) : the key
  // resolves through the finder to a flat index, the callable computes the value at that index.
  auto                       f    = kwk::view(
      kwk::of_shape = kwk::shape {4_c},
      kwk::finder   = kwk::associative(keys, std::size_t {0}),
      kwk::callable = [](auto i) { return 100 + static_cast<int>(i); });

  // The shape holds for the composed space too : layout, bundle, axes, accessor, finder,
  // callable, kind, order — no storage (function-backed).
  TTS_CONSTEXPR_EQUAL(pack_count(f), 8u);
  // It addresses by key (associative) and computes its values (function-backed).
  TTS_EXPECT(kwk::concepts::associative_collection<decltype(f)>);
  TTS_EXPECT(!kwk::concepts::indexable_collection<decltype(f)>);
  // The composed read : key -> finder index -> callable(index).
  TTS_EQUAL(f[ 10u ], 100);
  TTS_EQUAL(f[ 20u ], 101);
  TTS_EQUAL(f[ 30u ], 102);
  TTS_EQUAL(f[ 40u ], 103);
  // A key miss falls back to the finder's fallback index, then the callable.
  TTS_EQUAL(f[ 99u ], 100);
};
