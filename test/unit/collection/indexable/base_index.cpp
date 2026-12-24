//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

#include <cstdint>

//==================================================================================================
// Base index: the origin of the logical index space. The base is the pipeline's frame property:
// physical = logical - base, so the storage and every stage keep their plain 0-based domain.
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

TTS_CASE("Base index : an arbitrary origin via base_index = N_c")
{
  using namespace kwk::literals;

  float ref[ 5 ] = {10.f, 20.f, 30.f, 40.f, 50.f};
  auto  tb       = kwk::table(kwk::source = ref, kwk::shape {5_c}, kwk::base_index = 2_c);

  // Logical position k maps to physical k-2 : k = 2 -> 0.
  TTS_EQUAL(tb[ 2 ], 10.f);
  TTS_EQUAL(tb[ 4 ], 30.f);
  TTS_EQUAL(tb[ 6 ], 50.f);
};

TTS_CASE("Base index : a negative base_index shifts the origin below 0")
{
  using namespace kwk::literals;

  float ref[ 5 ] = {10.f, 20.f, 30.f, 40.f, 50.f};
  auto  v        = kwk::view(kwk::source = ref, kwk::shape {5_c}, kwk::base_index = -1_c);
  auto  t        = kwk::table(kwk::source = ref, kwk::shape {5_c}, kwk::base_index = -2_c);
  auto  v0       = kwk::view(kwk::source = ref, kwk::shape {5_c});

  TTS_EQUAL(v[ -1 ], 10.f);
  TTS_EQUAL(v[ 0 ], 20.f);
  TTS_EQUAL(v[ 3 ], 50.f);
  TTS_EQUAL(t[ -2 ], 10.f);
  TTS_EQUAL(t[ 2 ], 50.f);
  TTS_EQUAL(sizeof(v), sizeof(v0));
};

TTS_CASE("Base index : a negative base_index shifts the origin along every dimension")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {0.f, 1.f, 2.f, 3.f, 4.f, 5.f};
  auto  t        = kwk::table(kwk::source = ref, kwk::shape {2_c, 3_c}, kwk::base_index = -1_c);

  TTS_EQUAL((t[ -1, -1 ]), 0.f);
  TTS_EQUAL((t[ -1, 1 ]), 2.f);
  TTS_EQUAL((t[ 0, 1 ]), 5.f);

  auto row = t[ 0 ];
  TTS_EQUAL(row[ -1 ], 3.f);
  TTS_EQUAL(row[ 1 ], 5.f);
};

TTS_CASE("Base index : a boundary applies after the shift by a negative base_index")
{
  using namespace kwk::literals;

  float ref[ 4 ] = {10.f, 20.f, 30.f, 40.f};
  auto  w = kwk::view(kwk::source = ref, kwk::shape {4_c}, kwk::base_index = -1_c, kwk::wrap);
  auto  c = kwk::view(kwk::source = ref, kwk::shape {4_c}, kwk::base_index = -1_c, kwk::clamp);

  TTS_EQUAL(w[ -1 ], 10.f);
  TTS_EQUAL(w[ 3 ], 10.f);
  TTS_EQUAL(w[ -2 ], 40.f);
  TTS_EQUAL(c[ -5 ], 10.f);
  TTS_EQUAL(c[ 9 ], 40.f);
};

TTS_CASE("Base index : indexes start at a negative base_index")
{
  using namespace kwk::literals;

  float          ref[ 5 ] = {10.f, 20.f, 30.f, 40.f, 50.f};
  auto           v        = kwk::view(kwk::source = ref, kwk::shape {5_c}, kwk::base_index = -1_c);
  std::ptrdiff_t count    = 0;

  for(auto p: v->indexes(0))
  {
    TTS_EQUAL(static_cast<std::ptrdiff_t>(p), count - 1);
    TTS_EQUAL(v[ p ], ref[ count ]);
    ++count;
  }
  TTS_EQUAL(count, 5);
};

TTS_CASE("Base index : a slice keeps a negative base_index and counts slicer bounds from 0")
{
  using namespace kwk::literals;
  using kwk::_;

  int grid[ 12 ];
  for(int k = 0; k < 12; ++k) grid[ k ] = k;

  auto f      = kwk::view(kwk::source = grid, kwk::shape {3_c, 4_c}, kwk::base_index = -1_c);
  auto column = f[ _, 0 ];
  TTS_EQUAL((column[ -1, -1 ]), (f[ -1, 0 ]));
  TTS_EQUAL((column[ 1, -1 ]), (f[ 1, 0 ]));

  auto rows = f[ kwk::slicer {1, 3, 1}, _ ];
  TTS_EQUAL((rows[ -1, -1 ]), (f[ 0, -1 ]));
  TTS_EQUAL((rows[ 0, 2 ]), (f[ 1, 2 ]));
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
  float ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  t = kwk::table(kwk::source = ref, kwk::shape {2_c, 3_c}, kwk::base_index = 3000000000_c);

  // logical (3e9 + i, 3e9 + j) -> physical (i, j) -> flat i*3 + j.
  TTS_EQUAL((t[ 3000000000u, 3000000000u ]), 1.f); // (0, 0)
  TTS_EQUAL((t[ 3000000001u, 3000000002u ]), 6.f); // (1, 2)

  // Partial indexing : consuming logical row 3e9 + 1 anchors physical row 1.
  auto row = t[ 3000000001u ];
  TTS_EQUAL(row[ 3000000000u ], 4.f); // (1, 0)
  TTS_EQUAL(row[ 3000000002u ], 6.f); // (1, 2)
};

TTS_CASE("A base index known at run time applies to every axis")
{
  float ref[ 6 ] = {0.f, 1.f, 2.f, 3.f, 4.f, 5.f};
  int   origin   = -1;
  auto  t        = kwk::table(kwk::source = ref, kwk::shape {2, 3}, kwk::base_index = origin);

  TTS_EQUAL((t[ -1, -1 ]), 0.f);
  TTS_EQUAL((t[ 0, 1 ]), 5.f);
  TTS_EQUAL(t[ 0 ][ -1 ], 3.f);
};

TTS_CASE("A base index of {1, 0} starts axis 0 at 1 and axis 1 at 0")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {0.f, 1.f, 2.f, 3.f, 4.f, 5.f};
  auto  t        = kwk::table(
      kwk::source = ref, kwk::shape {2_c, 3_c}, kwk::base_index = kumi::tuple {1_c, 0_c});
  auto v0 = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});

  TTS_EQUAL((t[ 1, 0 ]), 0.f);
  TTS_EQUAL((t[ 1, 2 ]), 2.f);
  TTS_EQUAL((t[ 2, 0 ]), 3.f);
  TTS_EQUAL((t[ 2, 2 ]), 5.f);
  TTS_EQUAL(sizeof(kwk::view(kwk::source = ref,
                             kwk::shape {2_c, 3_c},
                             kwk::base_index = kumi::tuple {1_c, 0_c})),
            sizeof(v0));
};

TTS_CASE("A base index per axis takes negative and run-time origins")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {0.f, 1.f, 2.f, 3.f, 4.f, 5.f};
  int   first    = 1;
  auto  t =
      kwk::table(kwk::source = ref, kwk::shape {2, 3}, kwk::base_index = kumi::tuple {first, -2_c});

  TTS_EQUAL((t[ 1, -2 ]), 0.f);
  TTS_EQUAL((t[ 2, 0 ]), 5.f);
  TTS_EQUAL(t->accessor().base_origins<2>(),
            (kumi::tuple {kwk::config::index_type {1}, kwk::config::index_type {-2}}));

  auto row = t[ 2 ];
  TTS_EQUAL(row[ -2 ], 3.f);
  TTS_EQUAL(row[ 0 ], 5.f);

  auto slice = t[ 2, kwk::_ ];
  TTS_EQUAL(slice->shape(), (kwk::shape {1, 3}));
  TTS_EQUAL((slice[ 1, -2 ]), 3.f);
  TTS_EQUAL((slice[ 1, 0 ]), 5.f);
};

TTS_CASE("fill and copy walk each axis from its own base")
{
  using namespace kwk::literals;

  float src[ 6 ] = {0.f, 1.f, 2.f, 3.f, 4.f, 5.f};
  float dst[ 6 ] = {};
  auto  in       = kwk::view(
      kwk::source = src, kwk::shape {2_c, 3_c}, kwk::base_index = kumi::tuple {1_c, -2_c});
  auto out =
      kwk::view(kwk::source = dst, kwk::shape {2_c, 3_c}, kwk::base_index = kumi::tuple {-1, 4});

  kwk::copy(out, in);
  for(int i = 0; i < 6; ++i) TTS_EQUAL(dst[ i ], src[ i ]);

  kwk::fill(out, 7.f);
  for(int i = 0; i < 6; ++i) TTS_EQUAL(dst[ i ], 7.f);
};

TTS_CASE("indexes(d) starts at the base index of axis d")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {};
  auto  v        = kwk::view(
      kwk::source = ref, kwk::shape {2_c, 3_c}, kwk::base_index = kumi::tuple {1_c, -2_c});

  TTS_EQUAL(v->indexes(0).start(), 1);
  TTS_EQUAL(v->indexes(0).stop(), 3);
  TTS_EQUAL(v->indexes(1).start(), -2);
  TTS_EQUAL(v->indexes(1).stop(), 1);
};

TTS_CASE("A run-time base index outside kwk::config::index_type fails a KIWAKU_ASSUME")
{
  auto const wide = std::uint64_t {1} << 63;
  TTS_THROW(kwk::base_index = wide, char const*);
  TTS_THROW((kwk::base_index = kumi::tuple {0, wide}), char const*);
};
