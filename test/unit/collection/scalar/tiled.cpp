//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>
#include <algorithm>
#include <vector>

//==================================================================================================
// Uniform (scalar-kind) tiled shapes : a nested shape `{grid..., tile...}` over a single leaf.
// Indexing a tile consumes the grid axes and returns a sub-view of the tile ; the table owns the
// region (write-through aliases the parent), the view borrows it (the sub-view keeps the
// parent's source type).
//==================================================================================================

TTS_CASE("Scalar tiled table : 1D grid of 2D tiles")
{
  using namespace kwk::literals;

  float ref[ 16 ] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};

  auto  v         = kwk::table(kwk::source = ref,
                               kwk::shape {
                                   3, kwk::shape {2, 2}
  });

  for(std::ptrdiff_t i = 0; i < 3; ++i)
  {
    auto curr_tile = v[ i ];
    TTS_TYPE_IS(typename decltype(curr_tile)::source_type, typename decltype(v)::source_type);

    for(std::ptrdiff_t ti = 0; ti < 2; ++ti)
    {
      for(std::ptrdiff_t tj = 0; tj < 2; ++tj)
      {
        TTS_EQUAL((curr_tile[ ti, tj ]), (ref[ i * 4 + ti * 2 + tj ]));
      }
    }
  }
};

TTS_CASE("Scalar tiled table : 2D grid of 1D tiles")
{
  using namespace kwk::literals;

  float ref[ 12 ] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};

  auto  v         = kwk::table(kwk::source = ref,
                               kwk::shape {
                                   kwk::shape {2, 2},
                                    3
  });

  for(std::ptrdiff_t i = 0; i < 2; ++i)
  {
    for(std::ptrdiff_t j = 0; j < 2; ++j)
    {
      auto curr_tile = v[ i, j ];
      TTS_TYPE_IS(typename decltype(curr_tile)::source_type, typename decltype(v)::source_type);

      for(std::ptrdiff_t ti = 0; ti < 3; ++ti)
      {
        TTS_EQUAL(curr_tile[ ti ], (ref[ i * 6 + j * 3 + ti ]));
      }
    }
  }
};

TTS_CASE("Scalar tiled table : 2D grid of 2D tiles")
{
  using namespace kwk::literals;

  float ref[ 16 ] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};

  auto  v         = kwk::table(kwk::source = ref,
                               kwk::shape {
                                   kwk::shape {2, 2},
                                    kwk::shape {2, 2}
  });

  for(std::ptrdiff_t i = 0; i < 2; ++i)
  {
    for(std::ptrdiff_t j = 0; j < 2; ++j)
    {
      auto curr_tile = v[ i, j ];
      TTS_TYPE_IS(typename decltype(curr_tile)::source_type, typename decltype(v)::source_type);

      for(std::ptrdiff_t ti = 0; ti < 2; ++ti)
      {
        for(std::ptrdiff_t tj = 0; tj < 2; ++tj)
        {
          TTS_EQUAL((curr_tile[ ti, tj ]), (ref[ i * 8 + j * 4 + ti * 2 + tj ]));
        }
      }
    }
  }
};

TTS_CASE("Scalar tiled table : leaf addressing + tile views over a 1D grid of 2D tiles")
{
  using namespace kwk::literals;

  std::vector<int> src(3 * 2 * 2);
  for(std::size_t k = 0; k < src.size(); ++k) src[ k ] = static_cast<int>(k);

  // 3 tiles, each a 2x2 block : leaves (i, ti, tj), flat = i*4 + ti*2 + tj.
  auto g = kwk::table(kwk::source = src,
                      kwk::shape {
                          3_c, kwk::shape {2_c, 2_c}
  });

  TTS_EQUAL(g->ndim, 3);
  TTS_EQUAL(g->size(), 12);

  // Full (3-index) access addresses a leaf.
  TTS_EQUAL((g[ 0, 0, 0 ]), 0);
  TTS_EQUAL((g[ 1, 1, 1 ]), 7);
  TTS_EQUAL((g[ 2, 0, 1 ]), 9);
  TTS_EQUAL((g[ 2, 1, 1 ]), 11);

  // One index selects a whole tile : a 2x2 sub-view.
  auto tile = g[ 2 ];
  TTS_EQUAL(tile->ndim, 2);
  TTS_EQUAL(tile->size(), 4);
  TTS_EQUAL(tile->shape(), (kwk::shape {2_c, 2_c}));
  TTS_EQUAL((tile[ 0, 0 ]), 8);
  TTS_EQUAL((tile[ 1, 1 ]), 11);

  // Write-through from the tile aliases the owning grid.
  tile[ 0, 1 ] = 555;
  TTS_EQUAL((tile[ 0, 1 ]), 555);
  TTS_EQUAL((g[ 2, 0, 1 ]), 555);
};

TTS_CASE("Scalar tiled table : 2D grid of 2D tiles, tile shape/stride verified")
{
  using namespace kwk::literals;

  // 2x2 grid of 2x2 tiles = 16 leaves, flat = gi*8 + gj*4 + ti*2 + tj.
  std::vector<int> src(16);
  for(std::size_t k = 0; k < src.size(); ++k) src[ k ] = static_cast<int>(k);

  auto g = kwk::table(kwk::source = src,
                      kwk::shape {
                          kwk::shape {2_c, 2_c},
                           kwk::shape {2_c, 2_c}
  });

  TTS_EQUAL(g->ndim, 4);
  TTS_EQUAL(g->size(), 16);

  TTS_EQUAL((g[ 1, 1, 1, 1 ]), 15);
  TTS_EQUAL((g[ 0, 1, 1, 0 ]), 6);

  // Two indices select the tile at grid cell (1,0) : an inner 2x2 block.
  auto tile = g[ 1, 0 ];
  TTS_EQUAL(tile->ndim, 2);
  TTS_EQUAL(tile->shape(), (kwk::shape {2_c, 2_c}));
  TTS_EQUAL((tile[ 0, 0 ]), 8);
  TTS_EQUAL((tile[ 1, 1 ]), 11);

  // Write-through from the tile aliases the owning grid.
  tile[ 1, 0 ] = 321;
  TTS_EQUAL((tile[ 1, 0 ]), 321);
  TTS_EQUAL((g[ 1, 0, 1, 0 ]), 321);
};

//==================================================================================================
// View pairing : the same tiled shapes over a borrowed source. The tile sub-view keeps the
// parent's source type (no copy), and the re-based addressing is read-only for a const source.
//==================================================================================================

TTS_CASE("Scalar tiled view : 1D grid of 2D tiles")
{
  using namespace kwk::literals;

  float ref[ 16 ] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};

  auto  v         = kwk::view(kwk::source = ref,
                              kwk::shape {
                                  3, kwk::shape {2, 2}
  });

  for(std::ptrdiff_t i = 0; i < 3; ++i)
  {
    auto curr_tile = v[ i ];
    TTS_TYPE_IS(typename decltype(curr_tile)::source_type, typename decltype(v)::source_type);

    for(std::ptrdiff_t ti = 0; ti < 2; ++ti)
    {
      for(std::ptrdiff_t tj = 0; tj < 2; ++tj)
      {
        TTS_EQUAL((curr_tile[ ti, tj ]), (ref[ i * 4 + ti * 2 + tj ]));
      }
    }
  }
};

TTS_CASE("Scalar tiled view : 2D grid of 1D tiles")
{
  using namespace kwk::literals;

  float ref[ 12 ] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};

  auto  v         = kwk::view(kwk::source = ref,
                              kwk::shape {
                                  kwk::shape {2, 2},
                                   3
  });

  for(std::ptrdiff_t i = 0; i < 2; ++i)
  {
    for(std::ptrdiff_t j = 0; j < 2; ++j)
    {
      auto curr_tile = v[ i, j ];
      TTS_TYPE_IS(typename decltype(curr_tile)::source_type, typename decltype(v)::source_type);

      for(std::ptrdiff_t ti = 0; ti < 3; ++ti)
      {
        TTS_EQUAL(curr_tile[ ti ], (ref[ i * 6 + j * 3 + ti ]));
      }
    }
  }
};

TTS_CASE("Scalar tiled view : 2D grid of 2D tiles")
{
  using namespace kwk::literals;

  float ref[ 16 ] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};

  auto  v         = kwk::view(kwk::source = ref,
                              kwk::shape {
                                  kwk::shape {2, 2},
                                   kwk::shape {2, 2}
  });

  for(std::ptrdiff_t i = 0; i < 2; ++i)
  {
    for(std::ptrdiff_t j = 0; j < 2; ++j)
    {
      auto curr_tile = v[ i, j ];
      TTS_TYPE_IS(typename decltype(curr_tile)::source_type, typename decltype(v)::source_type);

      for(std::ptrdiff_t ti = 0; ti < 2; ++ti)
      {
        for(std::ptrdiff_t tj = 0; tj < 2; ++tj)
        {
          TTS_EQUAL((curr_tile[ ti, tj ]), (ref[ i * 8 + j * 4 + ti * 2 + tj ]));
        }
      }
    }
  }
};

TTS_CASE("Scalar tiled view : 3D grid with 2D tiles")
{
  using namespace kwk::literals;

  float ref[ 16 ] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};

  auto  v         = kwk::view(kwk::source = ref,
                              kwk::shape {
                                  2, 2, kwk::shape {2, 2}
  });

  for(std::ptrdiff_t i = 0; i < 2; ++i)
  {
    auto sub_range = v[ i ];
    for(std::ptrdiff_t j = 0; j < 2; ++j)
    {
      auto curr_tile = sub_range[ j ];
      TTS_TYPE_IS(typename decltype(curr_tile)::source_type, typename decltype(v)::source_type);

      for(std::ptrdiff_t ti = 0; ti < 2; ++ti)
      {
        for(std::ptrdiff_t tj = 0; tj < 2; ++tj)
        {
          TTS_EQUAL((curr_tile[ ti, tj ]), (ref[ i * 8 + j * 4 + ti * 2 + tj ]));
        }
      }
    }
  }
};
