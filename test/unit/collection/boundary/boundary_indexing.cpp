//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

//==================================================================================================
// Boundary conditions wired into a collection : a `kwk::view`/`kwk::table` carrying a boundary
// maps out-of-range logical positions before the read, so `operator[]` accepts any signed index.
//
//   clamp, wrap, mirror : the built-in projection rules.
//   extend<N>           : ghost-halo rule, N == 0 degenerates to clamp.
//   halo(rule)          : caller-defined haloing (the escape hatch).
//
// The raw (position, shape) -> position mapping and the domain(extent) protocol live in
// test/unit/utility/accessor/boundaries.cpp.
//==================================================================================================

TTS_CASE("Boundary collection : clamp / tile / mirror on a single-element view fold to it")
{
  using namespace kwk::literals;

  float ref[ 1 ] = {42.f};

  auto  vc       = kwk::view(kwk::source = ref, kwk::shape {1_c}, kwk::clamp);
  TTS_EQUAL(vc[ 0 ], 42.f);
  TTS_EQUAL(vc[ 3 ], 42.f);
  TTS_EQUAL(vc[ -1 ], 42.f);

  auto vt = kwk::view(kwk::source = ref, kwk::shape {1_c}, kwk::wrap);
  TTS_EQUAL(vt[ 0 ], 42.f);
  TTS_EQUAL(vt[ 2 ], 42.f);
  TTS_EQUAL(vt[ -4 ], 42.f);

  auto vm = kwk::view(kwk::source = ref, kwk::shape {1_c}, kwk::mirror);
  TTS_EQUAL(vm[ 0 ], 42.f);
  TTS_EQUAL(vm[ 3 ], 42.f);
  TTS_EQUAL(vm[ -1 ], 42.f);
};

TTS_CASE("Boundary collection : negative positions through mirror fold correctly")
{
  using namespace kwk::literals;

  float ref[ 4 ] = {0.f, 10.f, 20.f, 30.f};
  auto  vm       = kwk::view(kwk::source = ref, kwk::shape {4_c}, kwk::mirror);

  TTS_EQUAL(vm[ -1 ], 10.f); // mirror of -1 is 1
  TTS_EQUAL(vm[ -2 ], 20.f); // mirror of -2 is 2
  TTS_EQUAL(vm[ -3 ], 30.f); // mirror of -3 is 3
  TTS_EQUAL(vm[ -4 ], 20.f); // mirror of -4 is 2 (period fold)
};

TTS_CASE("Boundary collection : extend(N) admits a ghost halo past each edge")
{
  using namespace kwk::literals;

  // shape 5 over a 7-element buffer : extend<1> makes indices -1..5 legal, mapping 6 (and beyond)
  // onto the hal cell at 5, so the right halo actually reads the adjacent element of the buffer.
  float ref[ 7 ] = {0.f, 1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  ve       = kwk::view(kwk::source = ref, kwk::shape {5_c}, kwk::extend<1>);

  TTS_EQUAL(ve[ 0 ], 0.f);
  TTS_EQUAL(ve[ 4 ], 4.f);
  TTS_EQUAL(ve[ 5 ], 5.f); // first ghost cell past the edge reads the adjacent halo element
  TTS_EQUAL(ve[ 6 ], 5.f); // anything beyond the halo clamps onto the nearest hal cell
};

TTS_CASE("Boundary collection : halo(rule) lets the user define any boundary condition")
{
  using namespace kwk::literals;

  // A caller-written halo rule : periodize (fold any integer index into [0, sp-1]).
  auto periodic = [](auto i, auto s)
  {
    auto sp = static_cast<std::ptrdiff_t>(s);
    auto ip = static_cast<std::ptrdiff_t>(i);
    if(sp == 0) return std::ptrdiff_t {0};
    auto r = ip % sp;
    return r < 0 ? r + sp : r;
  };

  float ref[ 5 ] = {10.f, 11.f, 12.f, 13.f, 14.f};
  auto  vg       = kwk::view(kwk::source = ref, kwk::shape {5_c}, kwk::halo(periodic));

  TTS_EQUAL(vg[ 0 ], 10.f);
  TTS_EQUAL(vg[ 2 ], 12.f);
  TTS_EQUAL(vg[ 5 ], 10.f); // wraps around : the user's halo rule
  TTS_EQUAL(vg[ -3 ], 12.f);
};
