//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

TTS_CASE("Tiler : the paving formula (full-tile grid + per-leaf leftover)")
{
  using namespace kwk::literals;

  auto grid  = kwk::make_layout(kwk::shape {10_c}, kwk::order::row_major);
  auto block = kwk::make_layout(kwk::shape {3_c}, kwk::order::row_major);

  auto tiled = grid * block; // tensor product : 10 positions, each a block of 3
  TTS_EQUAL(tiled.shape(), (kwk::shape {10_c, 3_c}));
  TTS_EQUAL(tiled.stride(), (kwk::stride {3_c, 1_c}));
  TTS_EQUAL(tiled.size(), 30);

  // `pave` rewrites the tensor-tiled layout as { tensor quotient, remainder } : the grid of full
  // tiles merged with the per-leaf leftover (10 % 3 == 1 on the grid mode, 0 on the tile's own).
  auto paved = kwk::pave(tiled, block);
  TTS_EQUAL(paved.shape(),
            (kwk::shape {
                10_c, kwk::shape {1_c, 0_c}
  }));
  TTS_EQUAL(paved.stride(),
            (kwk::stride {
                1_c, kwk::stride {3_c, 1_c}
  }));
};

TTS_CASE("Tiler : the overlapping formula (leading block + per-leaf leftover)")
{
  using namespace kwk::literals;

  auto grid  = kwk::make_layout(kwk::shape {10_c}, kwk::order::row_major);
  auto block = kwk::make_layout(kwk::shape {3_c}, kwk::order::row_major);

  auto tiled = grid * block;

  // `overlap` takes the leading block (the direct-sum inverse) instead of the tensor quotient :
  // the grid keeps its (scaled) stride.
  auto overl = kwk::overlap(tiled, block);
  TTS_EQUAL(overl.shape(),
            (kwk::shape {
                10_c, kwk::shape {1_c, 0_c}
  }));
  TTS_EQUAL(overl.stride(),
            (kwk::stride {
                3_c, kwk::stride {3_c, 1_c}
  }));
};

TTS_CASE("Tiler : exact tiling leaves no leftover")
{
  using namespace kwk::literals;

  auto grid  = kwk::make_layout(kwk::shape {12_c}, kwk::order::row_major);
  auto block = kwk::make_layout(kwk::shape {3_c}, kwk::order::row_major);

  auto tiled = grid * block;

  auto paved = kwk::pave(tiled, block);
  TTS_EQUAL(paved.shape(),
            (kwk::shape {
                12_c, kwk::shape {0_c, 0_c}
  }));
  TTS_EQUAL(paved.stride(),
            (kwk::stride {
                1_c, kwk::stride {3_c, 1_c}
  }));
};

TTS_CASE("Tiler : the tiles/windows CPOs apply the scheme through layout[]")
{
  using namespace kwk::literals;

  auto grid  = kwk::make_layout(kwk::shape {10_c}, kwk::order::row_major);
  auto block = kwk::make_layout(kwk::shape {3_c}, kwk::order::row_major);

  auto tiled = grid * block;

  auto paved = kwk::pave(tiled, block);
  auto overl = kwk::overlap(tiled, block);

  auto t     = kwk::tiles(kwk::shape {3_c}); // paving tiler, 3-element tiles (row-major stride)
  TTS_EQUAL(tiled[ t ].shape(), paved.shape());
  TTS_EQUAL(tiled[ t ].stride(), paved.stride());

  auto w = kwk::windows(kwk::shape {3_c}); // overlapping tiler
  TTS_EQUAL(tiled[ w ].shape(), overl.shape());
  TTS_EQUAL(tiled[ w ].stride(), overl.stride());
};

TTS_CASE("A tiler keeps its tile's run-time extents and steps")
{
  using namespace kwk::literals;

  auto grid  = kwk::make_layout(kwk::shape {10_c}, kwk::order::row_major);
  auto block = kwk::make_layout(kwk::shape {3_c}, kwk::order::row_major);
  auto tiled = grid * block;

  auto t     = kwk::tiles(kwk::shape {3});
  TTS_EQUAL(t.shape(), kwk::shape {3});

  auto paved = kwk::pave(tiled, block);
  TTS_EQUAL(tiled[ t ].shape(), paved.shape());
  TTS_EQUAL(tiled[ t ].stride(), paved.stride());
  TTS_EQUAL(tiled[ t ].size(), paved.size());

  auto overl = kwk::overlap(tiled, block);
  auto w     = kwk::windows(kwk::shape {3}, kwk::stride {1});
  TTS_EQUAL(tiled[ w ].shape(), overl.shape());
  TTS_EQUAL(tiled[ w ].size(), overl.size());
};

TTS_CASE("A tiler over a static tile has the size of its solver")
{
  using namespace kwk::literals;

  TTS_EQUAL(sizeof(kwk::tiles(kwk::shape {3_c})), sizeof(kwk::pave));
  TTS_EQUAL(sizeof(kwk::windows(kwk::shape {3_c, 2_c})), sizeof(kwk::overlap));
};
