//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>
#include <vector>

//==================================================================================================
// Collection indexes over tiled (blocked) shapes : `indexes(dim)` enumerates the extent of axis
// `dim` in the *flattened* shape, so a flat `{grid..., tile...}` scans as [grid..., tile...].
// Leaf flat = grid-lead C order : {3, shape{2,2}} is [3,2,2] (flat i*4+ti*2+tj) and
// {shape{2,2},shape{2,2}} is [2,2,2,2] (flat g0*8+g1*4+t0*2+t1). Slicing the grid-axis index
// range selects whole tiles.
//==================================================================================================

TTS_CASE("Indexes : a 1D grid of 2D tiles scans the flattened [grid, tile, tile] axes")
{
  using namespace kwk::literals;

  std::vector<int> src(12);
  for(std::size_t k = 0; k < src.size(); ++k) src[ k ] = static_cast<int>(k);

  auto g = kwk::table(kwk::source = src,
                      kwk::shape {
                          3_c, kwk::shape {2_c, 2_c}
  });
  TTS_EQUAL(g->ndim, 3);

  std::size_t count = 0;
  for(auto i: g->indexes(0))      // grid axis      : 0..2
    for(auto ti: g->indexes(1))   // tile row       : 0..1
      for(auto tj: g->indexes(2)) // tile column    : 0..1
      {
        TTS_EQUAL((g[ i, ti, tj ]), static_cast<int>(i * 4 + ti * 2 + tj));
        ++count;
      }
  TTS_EQUAL(count, static_cast<std::size_t>(g->size()));
};

TTS_CASE("Indexes : a 2D grid of 2D tiles scans the flattened [g0, g1, t0, t1] axes")
{
  using namespace kwk::literals;

  std::vector<int> src(16);
  for(std::size_t k = 0; k < src.size(); ++k) src[ k ] = static_cast<int>(k);

  auto g = kwk::table(kwk::source = src,
                      kwk::shape {
                          kwk::shape {2_c, 2_c},
                           kwk::shape {2_c, 2_c}
  });
  TTS_EQUAL(g->ndim, 4);

  std::size_t count = 0;
  for(auto g0: g->indexes(0))
    for(auto g1: g->indexes(1))
      for(auto t0: g->indexes(2))
        for(auto t1: g->indexes(3))
        {
          TTS_EQUAL((g[ g0, g1, t0, t1 ]), static_cast<int>(g0 * 8 + g1 * 4 + t0 * 2 + t1));
          ++count;
        }
  TTS_EQUAL(count, static_cast<std::size_t>(g->size()));
};

TTS_CASE("Indexes : re-nesting the same ranges covers the same leaves in a different order")
{
  using namespace kwk::literals;

  std::vector<int> src(12);
  for(std::size_t k = 0; k < src.size(); ++k) src[ k ] = static_cast<int>(k);

  auto              g = kwk::table(kwk::source = src,
                                   kwk::shape {
                                       3_c, kwk::shape {2_c, 2_c}
  });

  // Cells hold their own flat index : reverse the nesting (tile-major) and every leaf is still
  // visited exactly once — the read-back sequence is a permutation of 0..11.
  std::vector<char> visited(12, 0);
  std::size_t       count = 0;
  for(auto tj: g->indexes(2))
    for(auto ti: g->indexes(1))
      for(auto i: g->indexes(0))
      {
        TTS_EXPECT(static_cast<std::size_t>(g[ i, ti, tj ]) < visited.size());
        visited[ static_cast<std::size_t>(g[ i, ti, tj ]) ] = 1;
        ++count;
      }
  TTS_EQUAL(count, static_cast<std::size_t>(g->size()));
  for(char b: visited) TTS_EQUAL(b == 1, true);
};

TTS_CASE("Indexes : view and table over the same tiled shape enumerate identical domains")
{
  using namespace kwk::literals;

  int  ref[ 12 ] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};

  auto v         = kwk::view(kwk::source = ref,
                             kwk::shape {
                                 3_c, kwk::shape {2_c, 2_c}
  });
  auto t         = kwk::table(kwk::source = ref,
                              kwk::shape {
                                  3_c, kwk::shape {2_c, 2_c}
  });

  TTS_EQUAL(v->shape(), t->shape());
  TTS_CONSTEXPR_EQUAL(v->ndim, t->ndim);

  std::size_t count = 0;
  for(auto i: v->indexes(0))
    for(auto ti: v->indexes(1))
      for(auto tj: v->indexes(2))
      {
        TTS_EQUAL((t[ i, ti, tj ]), (ref[ i * 4 + ti * 2 + tj ]));
        TTS_EQUAL((v[ i, ti, tj ]), (ref[ i * 4 + ti * 2 + tj ]));
        ++count;
      }
  TTS_EQUAL(count, static_cast<std::size_t>(t->size()));
};

TTS_CASE("Indexes : slicing the grid range selects whole tiles")
{
  using namespace kwk::literals;

  // 16 elements : the second table below owns a {2x2 grid} of {2x2 tiles} = 16 positions, and
  // the fill reads one source element per position (a 12-element source would read past it).
  std::vector<int> src(16);
  for(std::size_t k = 0; k < src.size(); ++k) src[ k ] = static_cast<int>(k);

  auto        g     = kwk::table(kwk::source = src,
                                 kwk::shape {
                                     3_c, kwk::shape {2_c, 2_c}
  });

  // at(1) : only tile 1 (leaves 4..7).
  std::size_t count = 0;
  for(auto i: g->indexes(0)[ kwk::at(1) ])
    for(auto ti: g->indexes(1))
      for(auto tj: g->indexes(2))
      {
        TTS_EQUAL((g[ i, ti, tj ]), static_cast<int>(4 + ti * 2 + tj));
        ++count;
      }
  TTS_EQUAL(count, 4u);

  // between(1, 3) : tiles 1 and 2 (leaves 4..11).
  count = 0;
  for(auto i: g->indexes(0)[ kwk::between(1, 3) ])
    for(auto ti: g->indexes(1))
      for(auto tj: g->indexes(2))
      {
        TTS_EQUAL((g[ i, ti, tj ]), static_cast<int>(i * 4 + ti * 2 + tj));
        ++count;
      }
  TTS_EQUAL(count, 8u);

  // at(0) on both grid axes of a 2x2 grid of 2x2 tiles : the (0,0) grid tile only.
  auto g2 = kwk::table(kwk::source = src,
                       kwk::shape {
                           kwk::shape {2_c, 2_c},
                            kwk::shape {2_c, 2_c}
  });
  count   = 0;
  for(auto g0: g2->indexes(0)[ kwk::at(0) ])
    for(auto g1: g2->indexes(1)[ kwk::at(0) ])
      for(auto t0: g2->indexes(2))
        for(auto t1: g2->indexes(3))
        {
          TTS_EQUAL((g2[ g0, g1, t0, t1 ]), static_cast<int>(t0 * 2 + t1));
          ++count;
        }
  TTS_EQUAL(count, 4u);
};
