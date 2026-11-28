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
// Ghost cells (MPI style) : a rank's view is anchored mid-buffer on storage that carries the
// halo, the halo data having been assembled from the neighbour ranks' tables first (the exchange
// is simulated by the buffer layout). kwk::extend<N> makes the ghost indices [-N, E-1+N] legal,
// passes them through to the neighbour region, and clamps anything beyond onto the nearest halo
// edge. The raw per-axis mapping lives in test/unit/utility/accessor/boundaries.cpp.
//==================================================================================================

TTS_CASE("Ghost cells : a 1-D rank reads its halo from the neighbour tables")
{
  using namespace kwk::literals;

  // A 1-D two-rank exchange, halo width 2 : the local rank owns 4 cells (301..304), the left
  // neighbour's last two cells (103, 104) and the right neighbour's first two cells (201, 202)
  // have been exchanged into the enclosing buffer. The view anchors the local region mid-buffer.
  float buf[ 8 ] = {103.f, 104.f, 301.f, 302.f, 303.f, 304.f, 201.f, 202.f};
  auto  v        = kwk::view(kwk::source = &buf[ 2 ], kwk::shape {4_c}, kwk::extend<2>);

  // The local region reads its own cells.
  TTS_EQUAL(v[ 0 ], 301.f);
  TTS_EQUAL(v[ 1 ], 302.f);
  TTS_EQUAL(v[ 2 ], 303.f);
  TTS_EQUAL(v[ 3 ], 304.f);

  // The ghost cells read the exchanged neighbour data : -2/-1 from the left rank, 4/5 from the
  // right rank.
  TTS_EQUAL(v[ -2 ], 103.f);
  TTS_EQUAL(v[ -1 ], 104.f);
  TTS_EQUAL(v[ 4 ], 201.f);
  TTS_EQUAL(v[ 5 ], 202.f);

  // Beyond the halo, the rule clamps onto the nearest halo edge (the neighbour's edge cell).
  TTS_EQUAL(v[ -3 ], 103.f);
  TTS_EQUAL(v[ 6 ], 202.f);

  // The widened identity window enumerates E + 2N positions per axis (the base -N is a windowing
  // detail, not part of the enumerated domain) : 0..5 read the buffer directly, 6..7 clamp onto
  // the halo edge.
  std::size_t count = 0;
  for(auto i: v->indexes(0))
  {
    if(static_cast<std::ptrdiff_t>(i) >= 6) TTS_EQUAL(v[ i ], 202.f); // clamps onto the halo edge
    ++count;
  }
  TTS_EQUAL(count, std::size_t {8});
};

TTS_CASE("Ghost cells : a 2-D Cartesian rank reads its halo from the four neighbours")
{
  using namespace kwk::literals;

  // A 2x2 local rank in a 4-rank Cartesian grid, halo width 1 : the 4x4 buffer carries the local
  // 2x2 (101..104), the top/bottom neighbour rows (801..804), the left/right neighbour columns
  // (701..704) and the four corner sentinels (900..903) exchanged from the diagonal ranks. The
  // view anchors the local block mid-buffer and carries the global row width (4) as its stride.
  float global[ 16 ] = {
      900.f,
      801.f,
      802.f,
      901.f, // corner, top neighbour, corner
      701.f,
      101.f,
      102.f,
      702.f, // left neighbour, local, right neighbour
      703.f,
      103.f,
      104.f,
      704.f,
      902.f,
      803.f,
      804.f,
      903.f // corner, bottom neighbour, corner
  };
  auto v = kwk::view(kwk::source = &global[ 5 ],
                     kwk::shape {2_c, 2_c},
                     kwk::of_stride = kwk::stride {4_c, 1_c},
                     kwk::extend<1>);

  // The local 2x2 block.
  TTS_EQUAL((v[ 0, 0 ]), 101.f);
  TTS_EQUAL((v[ 0, 1 ]), 102.f);
  TTS_EQUAL((v[ 1, 0 ]), 103.f);
  TTS_EQUAL((v[ 1, 1 ]), 104.f);

  // The edge halos read the four neighbours.
  TTS_EQUAL((v[ -1, 0 ]), 801.f); // top
  TTS_EQUAL((v[ -1, 1 ]), 802.f);
  TTS_EQUAL((v[ 2, 0 ]), 803.f); // bottom
  TTS_EQUAL((v[ 2, 1 ]), 804.f);
  TTS_EQUAL((v[ 0, -1 ]), 701.f); // left
  TTS_EQUAL((v[ 1, -1 ]), 703.f);
  TTS_EQUAL((v[ 0, 2 ]), 702.f); // right
  TTS_EQUAL((v[ 1, 2 ]), 704.f);

  // The corner halos read the diagonal ranks' sentinels.
  TTS_EQUAL((v[ -1, -1 ]), 900.f);
  TTS_EQUAL((v[ -1, 2 ]), 901.f);
  TTS_EQUAL((v[ 2, -1 ]), 902.f);
  TTS_EQUAL((v[ 2, 2 ]), 903.f);

  // Beyond the halo, each axis clamps onto its own halo edge.
  TTS_EQUAL((v[ -2, -2 ]), 900.f);
  TTS_EQUAL((v[ 3, 3 ]), 903.f);

  // The widened identity window : each axis enumerates E + 2N positions.
  std::size_t n0 = 0;
  for(auto i: v->indexes(0))
  {
    (void)i;
    ++n0;
  }
  std::size_t n1 = 0;
  for(auto j: v->indexes(1))
  {
    (void)j;
    ++n1;
  }
  TTS_EQUAL(n0, std::size_t {4});
  TTS_EQUAL(n1, std::size_t {4});
};

TTS_CASE("Ghost cells : a 2-D rank with a per-axis halo (extend<1, 2>)")
{
  using namespace kwk::literals;

  // A 2x3 local rank whose halo is 1 cell wide in the row direction and 2 in the column
  // direction : the 4x7 buffer carries the local 2x3 (101..113), the top/bottom neighbour rows
  // (801..807, 811..817), the left/right neighbour columns (701..714). The view anchors the local
  // block mid-buffer and carries the global row width (7) as its stride.
  float global[ 28 ] = {
      801.f, 802.f, 803.f, 804.f, 805.f, 806.f, 807.f, // top neighbour row
      701.f, 702.f, 101.f, 102.f, 103.f, 703.f, 704.f, // left halos, local, right halos
      711.f, 712.f, 111.f, 112.f, 113.f, 713.f, 714.f,
      811.f, 812.f, 813.f, 814.f, 815.f, 816.f, 817.f // bottom neighbour row
  };
  auto v = kwk::view(kwk::source = &global[ 9 ],
                     kwk::shape {2_c, 3_c},
                     kwk::of_stride = kwk::stride {7_c, 1_c},
                     kwk::extend<1, 2>);

  // The local 2x3 block.
  TTS_EQUAL((v[ 0, 0 ]), 101.f);
  TTS_EQUAL((v[ 0, 2 ]), 103.f);
  TTS_EQUAL((v[ 1, 0 ]), 111.f);
  TTS_EQUAL((v[ 1, 2 ]), 113.f);

  // The row halos (width 1) read the top/bottom neighbour rows, local columns only.
  TTS_EQUAL((v[ -1, 0 ]), 803.f);
  TTS_EQUAL((v[ -1, 2 ]), 805.f);
  TTS_EQUAL((v[ 2, 0 ]), 813.f);
  TTS_EQUAL((v[ 2, 2 ]), 815.f);

  // The column halos (width 2) read the left/right neighbour columns, one cell at a time.
  TTS_EQUAL((v[ 0, -1 ]), 702.f);
  TTS_EQUAL((v[ 0, -2 ]), 701.f);
  TTS_EQUAL((v[ 0, 3 ]), 703.f);
  TTS_EQUAL((v[ 0, 4 ]), 704.f);
  TTS_EQUAL((v[ 1, -2 ]), 711.f);
  TTS_EQUAL((v[ 1, 4 ]), 714.f);

  // Beyond the halo, each axis clamps onto its own halo edge : row -3 snaps to row -1, column 5
  // snaps to column 4.
  TTS_EQUAL((v[ -3, 0 ]), 803.f);
  TTS_EQUAL((v[ 0, 5 ]), 704.f);
  TTS_EQUAL((v[ -3, 5 ]), 807.f); // both clamped : (-1, 4) = global (0, 6)

  // Each axis enumerates its own widened window : 2 + 2*1 rows, 3 + 2*2 columns.
  std::size_t n0 = 0;
  for(auto i: v->indexes(0))
  {
    (void)i;
    ++n0;
  }
  std::size_t n1 = 0;
  for(auto j: v->indexes(1))
  {
    (void)j;
    ++n1;
  }
  TTS_EQUAL(n0, std::size_t {4});
  TTS_EQUAL(n1, std::size_t {7});
};

TTS_CASE("Ghost cells : a quantized tap snaps before the halo pass-through")
{
  using namespace kwk::literals;

  // The continuous front gate composes in front of the halo rule : the real tap snaps onto the
  // lattice first, then extend<2> passes the ghost index through to the neighbour region.
  float buf[ 8 ] = {103.f, 104.f, 301.f, 302.f, 303.f, 304.f, 201.f, 202.f};
  auto  v        = kwk::view(
      kwk::source = &buf[ 2 ], kwk::shape {4_c}, kwk::extend<2>, kwk::continuous = kwk::floor);

  TTS_EQUAL(v[ -2.3 ], 103.f); // floor(-2.3) = -3 -> clamps onto the halo edge -2
  TTS_EQUAL(v[ -1.2 ], 103.f); // floor(-1.2) = -2 -> left ghost
  TTS_EQUAL(v[ -0.7 ], 104.f); // floor(-0.7) = -1 -> left ghost
  TTS_EQUAL(v[ 3.6 ], 304.f);  // floor(3.6) = 3 -> local
  TTS_EQUAL(v[ 4.5 ], 201.f);  // floor(4.5) = 4 -> right ghost
  TTS_EQUAL(v[ 5.9 ], 202.f);  // floor(5.9) = 5 -> right ghost
  TTS_EQUAL(v[ 6.2 ], 202.f);  // floor(6.2) = 6 -> clamps onto the halo edge 5
};
