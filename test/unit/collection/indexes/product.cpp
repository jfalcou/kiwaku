//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>
#include <kumi/tuple.hpp>
#include <vector>

//==================================================================================================
// Collection indexes over product (SoA / AoS / AoSoA / SoAoS) kinds : `indexes(dim)` enumerates
// the *element* index domain of the collection (a property of the shape only), never the per-leaf
// byte layout. A field view `kwk::get<I>` shares that exact domain, so a scan over a field view
// reproduces the element scan of the record collection. Both row-major (SoA) and column-major
// (AoS) storage orders enumerate the same logical positions; only the flat element order in the
// value sequence changes.
//==================================================================================================

TTS_CASE("Product indexes : a flat SoA record scans the shared element domain field-by-field")
{
  using namespace kwk::literals;
  using K = kumi::tuple<int, long>;

  std::vector<K> src;
  for(int i = 0; i < 6; ++i) src.push_back(kumi::tuple {i, i * 100L});

  auto v = kwk::table(kwk::source = src, kwk::shape {2_c, 3_c});
  TTS_EQUAL(v->size(), 6);

  // Full-coordinate reads reconstruct every record : element (i, j) is flat i*3 + j.
  std::size_t count = 0;
  for(auto i: v->indexes(0))
    for(auto j: v->indexes(1))
    {
      auto const r = v[ i, j ];
      long const e = i * 3 + j;
      TTS_EQUAL((int)kumi::get<0>(r), e);
      TTS_EQUAL((long)kumi::get<1>(r), e * 100L);
      ++count;
    }
  TTS_EQUAL(count, static_cast<std::size_t>(v->size()));
};

TTS_CASE("Product indexes : field views share the record collection's index domain")
{
  using namespace kwk::literals;
  using K = kumi::tuple<int, long>;

  std::vector<K> src;
  for(int i = 0; i < 6; ++i) src.push_back(kumi::tuple {i, i * 100L});

  auto v  = kwk::table(kwk::source = src, kwk::shape {2_c, 3_c});
  auto f0 = kwk::get<0>(v);
  auto f1 = kwk::get<1>(v);

  // The field views expose the same structure and the same per-dimension extents.
  TTS_EQUAL(f0->shape(), v->shape());
  TTS_CONSTEXPR_EQUAL(f0->ndim, v->ndim);

  std::size_t count = 0;
  for(auto i: f0->indexes(0))
    for(auto j: f0->indexes(1))
    {
      long const e = i * 3 + j;
      TTS_EQUAL((f0[ i, j ]), e); // element scan of leaf 0
      TTS_EQUAL((f1[ i, j ]), e * 100L);
      TTS_EQUAL((f0[ i, j ]), (int)kumi::get<0>(v[ i, j ]));
      ++count;
    }
  TTS_EQUAL(count, static_cast<std::size_t>(v->size()));
};

TTS_CASE("Product indexes : SoA vs AoS enumeration covers the same logical positions")
{
  using namespace kwk::literals;
  using K = kumi::tuple<int, long>;

  std::vector<K> src;
  for(int i = 0; i < 6; ++i) src.push_back(kumi::tuple {i, i * 100L});

  auto soa = kwk::table(kwk::source = src, kwk::shape {2_c, 3_c});
  auto aos = kwk::table(
      kwk::source = src, kwk::shape {2_c, 3_c}, kwk::storage_order = kwk::column_major_order);

  // The index domains are identical : same extents, same shape, regardless of the byte layout.
  TTS_EQUAL(soa->shape(), aos->shape());

  std::size_t count = 0;
  for(auto i: soa->indexes(0))
    for(auto j: soa->indexes(1))
    {
      // Row-major (SoA) : element (i, j) is flat i*3 + j.
      TTS_EQUAL((int)kumi::get<0>(soa[ i, j ]), i * 3 + j);
      // Column-major (AoS) : element (i, j) is flat i + 2*j.
      TTS_EQUAL((int)kumi::get<0>(aos[ i, j ]), i + 2 * j);
      ++count;
    }
  TTS_EQUAL(count, static_cast<std::size_t>(soa->size()));
};

TTS_CASE("Product indexes : tiled (AoSoA) field views scan the flat [grid, tile] domain")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, long>;

  // 2x2 grid of 2x2 SoA tiles : flat axes [g0, g1, t0, t1], 16 records.
  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  std::vector<K> src;
  for(long i = 0; i < 16; ++i) src.push_back(kumi::tuple {(int)i, i * 1000L});

  auto v  = kwk::table(kwk::source = src, kwk::of_shape = shp);
  auto f0 = kwk::get<0>(v);
  auto f1 = kwk::get<1>(v);
  TTS_EQUAL(f0->shape(), v->shape());

  std::size_t count = 0;
  for(auto g0: f0->indexes(0))
    for(auto g1: f0->indexes(1))
      for(auto t0: f0->indexes(2))
        for(auto t1: f0->indexes(3))
        {
          long const e = g0 * 8 + g1 * 4 + t0 * 2 + t1;
          TTS_EQUAL((f0[ g0, g1, t0, t1 ]), e);
          TTS_EQUAL((f1[ g0, g1, t0, t1 ]), e * 1000L);
          TTS_EQUAL((f0[ g0, g1, t0, t1 ]), (int)kumi::get<0>(v[ g0, g1, t0, t1 ]));
          ++count;
        }
  TTS_EQUAL(count, static_cast<std::size_t>(v->size()));
};

TTS_CASE("Product indexes : SoAoS (tiled + interleaved) enumerates the same flat domain")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, long>;

  // 2x2 grid of 2x2 interleaved-record tiles : flat axes [g0, g1, t0, t1], 16 records.
  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  std::vector<K> src;
  for(long i = 0; i < 16; ++i) src.push_back(kumi::tuple {(int)i, i * 1000L});

  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::aos_order);

  // Fortran order over the flat axes : element (g0, g1, t0, t1) is flat g0 + 2*g1 + 4*t0 + 8*t1.
  std::size_t count = 0;
  for(auto g0: v->indexes(0))
    for(auto g1: v->indexes(1))
      for(auto t0: v->indexes(2))
        for(auto t1: v->indexes(3))
        {
          long const e = g0 + 2 * g1 + 4 * t0 + 8 * t1;
          auto const r = v[ g0, g1, t0, t1 ];
          TTS_EQUAL((int)kumi::get<0>(r), e);
          TTS_EQUAL((long)kumi::get<1>(r), e * 1000L);
          ++count;
        }
  TTS_EQUAL(count, static_cast<std::size_t>(v->size()));
};
