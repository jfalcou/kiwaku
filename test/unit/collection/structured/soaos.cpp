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
// SoAoS : an interleaved (AoS) storage order over a tiled (nested) shape. The region is `count`
// back-to-back interleaved records (`count · R` bytes) — a tile is just a block of the shared
// index domain, so the byte layout is the flat AoS layout and only the element index domain
// changes (Fortran order over the flat axes). These cases lock that : the fiber origins are the
// in-record prefixes (NO tile scaling), every per-axis byte step is the record size, and
// tiling, slicing and field views all alias the same interleaved records.
//==================================================================================================
TTS_CASE("Product kind : interleaved order over tiled shape (SoAoS) keeps the flat AoS byte layout")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, long, double>; // record size R = 24, in-record prefixes 0 / 8 / 16

  // 2x3 grid of 2x3 interleaved-record tiles : 36 records, region 36 * 24 = 864 bytes.
  auto shp = kwk::shape {
      2_c, 3_c, kwk::shape {2_c, 3_c}
  };
  std::vector<K> src;
  for(int i = 0; i < 36; ++i) src.push_back(kumi::tuple {i, i * 1000L, i * 0.5});
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::aos_order);
  TTS_EQUAL(v->size(), 36u);

  // Fiber origins are the in-record prefixes, unscaled by the tile element count (record k sits
  // at byte k * R, so the first record's leaf I sits at prefix_I).
  TTS_EQUAL(v->topology().offset<0>(), 0u);
  TTS_EQUAL(v->topology().offset<1>(), 8u);
  TTS_EQUAL(v->topology().offset<2>(), 16u);

  // The tiled interleaved index domain is Fortran order over the flat axes [g0, g1, t0, t1]
  // (extents [2, 3, 2, 3], element strides [1, 2, 6, 12]).
  for(int g0 = 0; g0 < 2; ++g0)
    for(int g1 = 0; g1 < 3; ++g1)
      for(int t0 = 0; t0 < 2; ++t0)
        for(int t1 = 0; t1 < 3; ++t1)
        {
          int const  e = g0 + 2 * g1 + 6 * t0 + 12 * t1;
          auto const r = v[ g0, g1, t0, t1 ];
          TTS_EQUAL((int)kumi::get<0>(r), e);
          TTS_EQUAL((long)kumi::get<1>(r), e * 1000L);
          TTS_EQUAL((double)kumi::get<2>(r), e * 0.5);
        }

  // Physical layout : record k at byte k * 24, leaf I at k * 24 + prefix_I.
  auto const* b = reinterpret_cast<unsigned char const*>(v->storage().data());
  TTS_EQUAL(*reinterpret_cast<int const*>(b), 0);
  TTS_EQUAL(*reinterpret_cast<long const*>(b + 8), 0L);
  TTS_EQUAL(*reinterpret_cast<double const*>(b + 16), 0.0);
  TTS_EQUAL(*reinterpret_cast<int const*>(b + 24), 1);
  TTS_EQUAL(*reinterpret_cast<long const*>(b + 24 + 8), 1000L);
};

TTS_CASE(
    "Product kind : SoAoS tile sub-views and (sliced) field views alias the interleaved records")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, long, double>;

  auto shp = kwk::shape {
      2_c, 3_c, kwk::shape {2_c, 3_c}
  };
  std::vector<K> src;
  for(int i = 0; i < 36; ++i) src.push_back(kumi::tuple {i, i * 1000L, i * 0.5});
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::aos_order);

  // Tile (1,2) starts at flat element 1 * 1 + 2 * 2 = 5; its inner shape {2,3} keeps the parent
  // tile-axis element strides {6, 12}, so the 6 records are 5, 7, 11, 13, 17, 19.
  auto tile = v[ 1, 2 ];
  TTS_EQUAL(tile->size(), 6u);
  for(int t0 = 0; t0 < 2; ++t0)
    for(int t1 = 0; t1 < 3; ++t1)
    {
      int const  e = 5 + 6 * t0 + 12 * t1;
      auto const r = tile[ t0, t1 ];
      TTS_EQUAL((int)kumi::get<0>(r), e);
      TTS_EQUAL((long)kumi::get<1>(r), e * 1000L);
    }

  // Field views pace every axis by the record size, so each scalar lands on its own fibre.
  auto f0 = kwk::get<0>(v);
  auto f1 = kwk::get<1>(v);
  auto f2 = kwk::get<2>(v);
  TTS_EQUAL(f0->kind(), (kwk::as<int>()));
  TTS_EQUAL(f2->kind(), (kwk::as<double>()));
  TTS_EQUAL(f2->size(), 36u);
  for(int g0 = 0; g0 < 2; ++g0)
    for(int g1 = 0; g1 < 3; ++g1)
      for(int t0 = 0; t0 < 2; ++t0)
        for(int t1 = 0; t1 < 3; ++t1)
        {
          int const e = g0 + 2 * g1 + 6 * t0 + 12 * t1;
          TTS_EQUAL((f0[ g0, g1, t0, t1 ]), e);
          TTS_EQUAL((f1[ g0, g1, t0, t1 ]), e * 1000L);
          TTS_EQUAL((f2[ g0, g1, t0, t1 ]), e * 0.5);
        }

  // Sliced field view : f2[1,2] starts at the same flat element 5 and keeps strides {6, 12}.
  auto f2v = f2[ 1, 2 ];
  TTS_EQUAL(f2v->size(), 6u);
  for(int t0 = 0; t0 < 2; ++t0)
    for(int t1 = 0; t1 < 3; ++t1) TTS_EQUAL((f2v[ t0, t1 ]), (5 + 6 * t0 + 12 * t1) * 0.5);

  // Write through the sliced field view aliases the parent record.
  f2v[ 1, 2 ] = -9.0; // flat 5 + 6 + 24 = 35
  TTS_EQUAL((double)kumi::get<2>(v[ 1, 2, 1, 2 ]), -9.0);
  f2v[ 1, 2 ]                   = 35 * 0.5;

  // Write through the parent record proxy aliases the field views.
  kumi::get<0>(v[ 0, 1, 1, 2 ]) = 42; // flat 0 + 2 + 6 + 24 = 32
  TTS_EQUAL((f0[ 0, 1, 1, 2 ]), 42);
};

TTS_CASE("Product kind : kwk::copy between SoAoS (tiled + interleaved) regions of the same shape")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, long, double>;

  auto shp = kwk::shape {
      2_c, 3_c, kwk::shape {2_c, 3_c}
  };
  std::vector<K> src;
  for(int i = 0; i < 36; ++i) src.push_back(kumi::tuple {i + 100, (i + 200) * 1L, (i + 300) * 0.5});

  // A tiled interleaved source, and an empty tiled interleaved destination of the same shape.
  auto s = kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::aos_order);
  auto dst = kwk::table(kwk::as<K>(), kwk::of_shape = shp, kwk::storage_order = kwk::aos_order);
  kwk::copy(dst, s);

  // Every record lands on the correct grid/tile coordinate — the copy honours the same per-leaf
  // address as the population paths.
  for(int g0 = 0; g0 < 2; ++g0)
    for(int g1 = 0; g1 < 3; ++g1)
      for(int t0 = 0; t0 < 2; ++t0)
        for(int t1 = 0; t1 < 3; ++t1)
        {
          int const  e = g0 + 2 * g1 + 6 * t0 + 12 * t1;
          auto const r = dst[ g0, g1, t0, t1 ];
          TTS_EQUAL((int)kumi::get<0>(r), e + 100);
          TTS_EQUAL((long)kumi::get<1>(r), e + 200);
          TTS_EQUAL((double)kumi::get<2>(r), (e + 300) * 0.5);
        }
};

TTS_CASE("Product kind : 3-deep nested tiles with interleaved (AoS) order")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, long>; // record size R = 16, in-record prefixes 0 / 8

  // 3-deep : a 2x2 grid of 3x2 interleaved-record tiles. Flat axes [g0, g1, t0, t1] of extents
  // [2, 2, 3, 2], 24 records.
  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {3_c, 2_c}
  };
  std::vector<K> src;
  for(long i = 0; i < 24; ++i) src.push_back(kumi::tuple {(int)i, i * 10L});
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::aos_order);
  TTS_EQUAL(v->size(), 24u);

  // Unscaled in-record origins, whatever the tiling depth.
  TTS_EQUAL(v->topology().offset<0>(), 0u);
  TTS_EQUAL(v->topology().offset<1>(), 8u);

  // Fortran order over the flat axes : element strides [1, 2, 4, 12].
  for(int g0 = 0; g0 < 2; ++g0)
    for(int g1 = 0; g1 < 2; ++g1)
      for(int t0 = 0; t0 < 3; ++t0)
        for(int t1 = 0; t1 < 2; ++t1)
        {
          int const  e = g0 + 2 * g1 + 4 * t0 + 12 * t1;
          auto const r = v[ g0, g1, t0, t1 ];
          TTS_EQUAL((int)kumi::get<0>(r), e);
          TTS_EQUAL((long)kumi::get<1>(r), e * 10L);
        }

  // Deep slice : v[1,0] starts at flat element 1, inner shape {3,2} with strides {4, 12}.
  auto tile = v[ 1, 0 ];
  TTS_EQUAL(tile->size(), 6u);
  for(int t0 = 0; t0 < 3; ++t0)
    for(int t1 = 0; t1 < 2; ++t1)
    {
      int const  e = 1 + 4 * t0 + 12 * t1;
      auto const r = tile[ t0, t1 ];
      TTS_EQUAL((int)kumi::get<0>(r), e);
      TTS_EQUAL((long)kumi::get<1>(r), e * 10L);
    }
};

TTS_CASE("Product kind : 3-deep nested shape with interleaved (AoS) order — field views")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, long>; // record size R = 16, in-record prefixes 0 / 8

  // 3-deep : a 2x2 outer structure of 3x2 inner groups, 24 interleaved records.
  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {3_c, 2_c}
  };
  std::vector<K> src;
  for(long i = 0; i < 24; ++i) src.push_back(kumi::tuple {(int)i, i * 10L});
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::aos_order);
  TTS_EQUAL(v->size(), 24u);

  // The field view is the BARE FIBER of the leaf's element at origin 0, carrying the field's leaf
  // index (a one-fiber space is a fiber, never a bundle), and keeps the parent's axes whole —
  // every axis paces by the record: the record run W·R = 6·16 = 96 for this 6-record inner group
  // (the block pitch), then the record size R = 16 (the read resolves it to the flat i·R walk).
  auto f0 = kwk::get<0>(v);
  auto f1 = kwk::get<1>(v);
  TTS_EQUAL(f0->size(), 24u);
  TTS_EQUAL(f1->kind(), (kwk::as<long>()));
  using f0topo = std::remove_cvref_t<decltype(f0->topology())>;
  using f1topo = std::remove_cvref_t<decltype(f1->topology())>;
  TTS_TYPE_IS((f0topo), (kwk::fiber_t<int, 0, 0>));
  TTS_TYPE_IS((f1topo), (kwk::fiber_t<long, 0, 1>));
  // The byte world the field view keeps is the PARENT's axes whole : the record run (the field
  // is LAST on the parent's axes) — every record paced at its aligned size R = 16, so the step
  // is leaf-INDEPENDENT — pinned through the field view's own axes (read with its own shape).
  using f0axt = std::remove_cvref_t<decltype(f0->axes())>;
  using f1axt = std::remove_cvref_t<decltype(f1->axes())>;
  using f0sht = std::remove_cvref_t<decltype(f0->shape())>;
  using f1sht = std::remove_cvref_t<decltype(f1->shape())>;
  TTS_TYPE_IS((f0axt), (f1axt));
  TTS_EQUAL((kwk::__::aligned_prefix<f0axt::record, kwk::__::leaf_count_v<f0axt::record>>(1)),
            std::size_t {16});                           // R
  TTS_CONSTEXPR_EQUAL((f0axt::blocked<f0sht>()), false); // the record run : never blocked
  TTS_EQUAL((f0axt::step<f0sht>(std::size_t {1}, sizeof(int))), std::size_t {16});
  TTS_EQUAL((f0axt::step<f0sht>(std::size_t {1}, sizeof(long))), std::size_t {16});
  // The f1 view reads the same record run with its own shape : the same leaf-independent step.
  TTS_EQUAL((f1axt::step<f1sht>(std::size_t {1}, sizeof(long))), std::size_t {16});

  // Fortran order over the flat axes [g0, g1, t0, t1] : element strides [1, 2, 4, 12].
  for(int g0 = 0; g0 < 2; ++g0)
    for(int g1 = 0; g1 < 2; ++g1)
      for(int t0 = 0; t0 < 3; ++t0)
        for(int t1 = 0; t1 < 2; ++t1)
        {
          int const e = g0 + 2 * g1 + 4 * t0 + 12 * t1;
          TTS_EQUAL((f0[ g0, g1, t0, t1 ]), e);
          TTS_EQUAL((f1[ g0, g1, t0, t1 ]), e * 10L);
        }

  // Write through the field view aliases the parent's interleaved record.
  f1[ 1, 1, 2, 1 ] = 7L; // flat 1 + 2 + 8 + 12 = 23
  TTS_EQUAL((long)kumi::get<1>(v[ 1, 1, 2, 1 ]), 7L);
  f1[ 1, 1, 2, 1 ] = 23 * 10L;
};

TTS_CASE("Product kind : flat multi-dim interleaved field view slice paces by the record size")
{
  using namespace kwk::literals;
  using K = kumi::tuple<int, double>; // record size R = 16

  std::vector<K> src;
  for(int i = 0; i < 6; ++i) src.push_back(kumi::tuple {i, i * 1.5});
  auto v =
      kwk::table(kwk::source = src, kwk::shape {2_c, 3_c}, kwk::storage_order = kwk::aos_order);

  auto f0  = kwk::get<0>(v);
  // Fortran element strides [1, 2] : row 1 starts at flat element 1 and holds elements 1, 3, 5.
  // Slicing the field view re-points by the record size (1 * 16), not by the leaf size.
  auto row = f0[ 1 ];
  TTS_EQUAL(row->size(), 3u);
  for(int j = 0; j < 3; ++j) TTS_EQUAL((row[ j ]), 1 + 2 * j);
};
