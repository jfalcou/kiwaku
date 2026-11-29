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
// Base index : the origin of the logical index space. The base is the pipeline's frame property
// (a trailing carrier in the accessor chain) : physical = logical - base, so the storage and
// every subsequent stage (boundary, traversal) keep their plain 0-based domain.
//
//   c_index       : base 0 — logical == physical (identity).
//   fortran_index : base 1 — logical 1 maps to physical 0 (classic 1-based indexing).
//   base_index = kumi::index<N> : any caller-chosen origin.
//
// The cases tagged (view) borrow the source; the rest own it — the chain is identical, so both
// kinds address the same bytes.
//==================================================================================================

TTS_CASE("Base index : c_index (0-based) is the identity origin")
{
  using namespace kwk::literals;

  float ref[ 5 ] = {10.f, 20.f, 30.f, 40.f, 50.f};
  auto  tc       = kwk::table(kwk::source = ref, kwk::shape {5_c}, kwk::c_index);

  for(std::size_t i = 0; i < 5; ++i) TTS_EQUAL(tc[ i ], ref[ i ]);
};

TTS_CASE("Base index : c_index collapses to the default chain (view)")
{
  using namespace kwk::literals;

  float ref[ 5 ] = {10.f, 20.f, 30.f, 40.f, 50.f};

  auto  v        = kwk::view(kwk::source = ref, kwk::shape {5_c});
  auto  vc       = kwk::view(kwk::source = ref, kwk::shape {5_c}, kwk::c_index);

  // A 0-based base index collapses to the default affine sink : the two views address identical
  // bytes with identical types (the base carrier is elided when the base is 0).
  TTS_TYPE_IS(decltype(v), decltype(vc));
  for(std::size_t i = 0; i < 5; ++i) TTS_EQUAL(vc[ i ], v[ i ]);
  TTS_EQUAL(vc[ 0 ], 10.f);
  TTS_EQUAL(vc[ 4 ], 50.f);
};

TTS_CASE("Base index : fortran_index shifts the origin to 1 (1D)")
{
  using namespace kwk::literals;

  float ref[ 5 ] = {10.f, 20.f, 30.f, 40.f, 50.f};
  auto  tf       = kwk::table(kwk::source = ref, kwk::shape {5_c}, kwk::fortran_index);

  // Logical position 1 is physical 0 ; logical position 5 is physical 4.
  TTS_EQUAL(tf[ 1 ], 10.f);
  TTS_EQUAL(tf[ 5 ], 50.f);
};

TTS_CASE("Base index : fortran_index shifts the origin to 1 (1D) (view)")
{
  using namespace kwk::literals;

  float ref[ 5 ] = {10.f, 20.f, 30.f, 40.f, 50.f};

  // Index 1 ... 5 address elements 0 ... 4 under a 1-based origin.
  auto  vf       = kwk::view(kwk::source = ref, kwk::shape {5_c}, kwk::fortran_index);
  auto  ref0     = kwk::view(kwk::source = ref, kwk::shape {5_c});

  TTS_EQUAL(vf[ 1 ], 10.f);
  TTS_EQUAL(vf[ 2 ], 20.f);
  TTS_EQUAL(vf[ 5 ], 50.f);

  // The stored byte offsets are unchanged: the base lives purely in the traversal's origin, so a
  // 1-based view is the same size as its 0-based sibling.
  TTS_EQUAL(sizeof(vf), sizeof(ref0));
};

TTS_CASE("Base index : an arbitrary origin via base_index = kumi::index<N>")
{
  using namespace kwk::literals;

  float ref[ 5 ] = {10.f, 20.f, 30.f, 40.f, 50.f};
  auto  tb = kwk::table(kwk::source = ref, kwk::shape {5_c}, kwk::base_index = kumi::index<2>);

  // Logical position k maps to physical k-2 : k = 2 -> 0.
  TTS_EQUAL(tb[ 2 ], 10.f);
  TTS_EQUAL(tb[ 4 ], 30.f);
  TTS_EQUAL(tb[ 6 ], 50.f);
};

TTS_CASE("Base index : 2-D geographic reads on both axes")
{
  using namespace kwk::literals;

  // A 2x3 row-major region : physical flat = i*3 + j.
  float ref[ 6 ] = {0.f, 1.f, 2.f, 3.f, 4.f, 5.f};
  auto  t        = kwk::table(kwk::source = ref, kwk::shape {2_c, 3_c}, kwk::fortran_index);

  // logical (i,j) -> physical (i-1, j-1) -> flat (i-1)*3 + (j-1).
  TTS_EQUAL((t[ 1, 1 ]), 0.f);
  TTS_EQUAL((t[ 1, 3 ]), 2.f);
  TTS_EQUAL((t[ 2, 3 ]), 5.f);
};

TTS_CASE("Base index : fortran_index shifts the origin along every dimension (2D) (view)")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};

  // 2x3 row-major : (i,j) flat = i*3 + j.
  auto  v0       = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});
  auto  vf       = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c}, kwk::fortran_index);

  // Under a 1-based origin, logical (i,j) maps to 0-based (i-1, j-1) -> flat (i-1)*3 + (j-1).
  auto  f11      = vf[ 1, 1 ];
  auto  f12      = vf[ 1, 2 ];
  auto  f23      = vf[ 2, 3 ];
  TTS_EQUAL(f11, 1.f);
  TTS_EQUAL(f12, 2.f);
  TTS_EQUAL(f23, 6.f);

  auto a00 = v0[ 0, 0 ];
  auto a12 = v0[ 1, 2 ];
  TTS_EQUAL(a00, 1.f);
  TTS_EQUAL(a12, 6.f);
};

TTS_CASE("Base index : a boundary wraps the physical index after the base shift")
{
  using namespace kwk::literals;

  // 1-based origin : logical i -> physical i-1. wrap then folds the physical index into [0, 3].
  float ref[ 4 ] = {10.f, 20.f, 30.f, 40.f};
  auto  t        = kwk::table(kwk::source = ref, kwk::shape {4_c}, kwk::fortran_index, kwk::wrap);

  // logical 1 -> physical 0 ; logical 4 -> physical 3.
  TTS_EQUAL(t[ 1 ], 10.f);
  TTS_EQUAL(t[ 4 ], 40.f);

  // logical 5 -> physical 4 -> wrap folds to 0 -> ref[0].
  TTS_EQUAL(t[ 5 ], 10.f);
};

TTS_CASE("Base index : a boundary clamps a below-base index before the sink sees it (view)")
{
  using namespace kwk::literals;

  float ref[ 5 ] = {10.f, 20.f, 30.f, 40.f, 50.f};

  // Under a 1-based origin the physical offset of logical index `i` is `i - 1`, so a below-base
  // request like `[0]` maps to a *negative* physical offset. That must be caught by the boundary
  // (the restriction runs *before* the sink), so the affine sink never flattens a negative offset.
  auto  vfb      = kwk::view(kwk::source = ref, kwk::shape {5_c}, kwk::fortran_index, kwk::clamp);

  TTS_EQUAL(vfb[ 0 ], 10.f); // below-base clamps to physical 0
  TTS_EQUAL(vfb[ 1 ], 10.f);
  TTS_EQUAL(vfb[ 5 ], 50.f); // top clamps to physical 4
  TTS_EQUAL(vfb[ 6 ], 50.f);
};

TTS_CASE("Base index : a static origin wider than the coordinate domain stays exact")
{
  using namespace kwk::literals;

  // The origin is unbounded by the extent or the coordinate domain : a static base past INT_MAX
  // keeps the full-pack read exact (the element-count domain) and the partial-indexing anchor
  // exact in the same domain.
  float ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  t        = kwk::table(
      kwk::source = ref, kwk::shape {2_c, 3_c}, kwk::base_index = kumi::index<3000000000u>);

  // logical (3e9 + i, 3e9 + j) -> physical (i, j) -> flat i*3 + j.
  TTS_EQUAL((t[ 3000000000u, 3000000000u ]), 1.f); // (0, 0)
  TTS_EQUAL((t[ 3000000001u, 3000000002u ]), 6.f); // (1, 2)

  // Partial indexing : consuming logical row 3e9 + 1 anchors physical row 1.
  auto row = t[ 3000000001u ];
  TTS_EQUAL(row[ 3000000000u ], 4.f); // (1, 0)
  TTS_EQUAL(row[ 3000000002u ], 6.f); // (1, 2)
};
