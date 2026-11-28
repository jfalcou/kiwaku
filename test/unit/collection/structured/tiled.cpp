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
// Product shapes over a nested (grid-of-tiles) geometry. The canonical table is built in SoA, so
// the record axis is spliced FIRST : the reading is the flat SoA over the WHOLE domain — one
// aligned region per leaf, back-to-back — whatever the nesting depth. The nesting only names the
// index coordinates (grid, then tile); it never groups the field runs. The bundle (not the
// collection) is the single authority for this addressing, so a nested region populates and reads
// with no layout special-casing anywhere in the collection.
//==================================================================================================
TTS_CASE("Product kind : a nested shape in SoA populates and reads layout-agnostically")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, long>;

  // A 2x2 grid of 2x2 tiles : flat axes [g0, g1, t0, t1], 16 records.
  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };

  std::vector<K> src;
  for(long i = 0; i < 16; ++i) src.push_back(kumi::tuple {(int)i, i * 1000L});

  // Populate a flat-SoA region (the record axis spliced first) from an interleaved
  // array-of-structures memory source.
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp);
  TTS_EQUAL(v->size(), 16);

  // Full-coordinate reads reconstruct every record in C (flat) order.
  for(int g0 = 0; g0 < 2; ++g0)
    for(int g1 = 0; g1 < 2; ++g1)
      for(int t0 = 0; t0 < 2; ++t0)
        for(int t1 = 0; t1 < 2; ++t1)
        {
          auto const r = v[ g0, g1, t0, t1 ];
          int const  e = g0 * 8 + g1 * 4 + t0 * 2 + t1;
          TTS_EQUAL((int)kumi::get<0>(r), e);
          TTS_EQUAL((long)kumi::get<1>(r), e * 1000L);
        }

  // Physical flat-SoA layout : leaf 0's 16 ints, then leaf 1's 16 longs at the aligned origin
  // 16 * sizeof(int) = 64 — the field runs span the WHOLE domain, tiles included.
  auto const* b = reinterpret_cast<unsigned char const*>(v->storage().data());
  TTS_EQUAL(*reinterpret_cast<int const*>(b), 0);                   // flat 0 : leaf0 elem (0,0)
  TTS_EQUAL(*reinterpret_cast<int const*>(b + sizeof(int)), 1);     // flat 1 : leaf0 elem (0,1)
  TTS_EQUAL(*reinterpret_cast<int const*>(b + 2 * sizeof(int)), 2); // flat 2 : leaf0 elem (1,0)
  TTS_EQUAL(*reinterpret_cast<long const*>(b + 64), 0L);            // leaf1 elem (0,0)
  TTS_EQUAL(*reinterpret_cast<long const*>(b + 72), 1000L);         // leaf1 elem (0,1)
};

TTS_CASE("Product kind : tiled shape sub-view re-anchors to the selected tile")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, long>;

  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  std::vector<K> src;
  for(long i = 0; i < 16; ++i) src.push_back(kumi::tuple {(int)i, i * 1000L});
  auto v    = kwk::table(kwk::source = src, kwk::of_shape = shp);

  // Select tile (1,0) : a 2x2 sub-view whose records are flat indices 8..11. Re-anchoring re-bases
  // each leaf fibre onto the tile's first element (a flat offset into the leaf's whole-domain run).
  auto tile = v[ 1, 0 ];
  TTS_EQUAL(tile->size(), 4);
  for(int t0 = 0; t0 < 2; ++t0)
    for(int t1 = 0; t1 < 2; ++t1)
    {
      auto const r = tile[ t0, t1 ];
      int const  e = 8 + t0 * 2 + t1;
      TTS_EQUAL((int)kumi::get<0>(r), e);
      TTS_EQUAL((long)kumi::get<1>(r), e * 1000L);
    }

  // Write-through on the sub-view aliases the parent.
  auto r0          = tile[ 0, 1 ];
  kumi::get<0>(r0) = -1;
  auto const rp    = v[ 1, 0, 0, 1 ];
  TTS_EQUAL((int)kumi::get<0>(rp), -1);
};

TTS_CASE("Product kind : a tile sub-view reads flat, the axes being the (kind, order) fact")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, long>; // leaves 4 + 8 bytes

  // A 2x2 grid of 2x2 tiles : the record axis is spliced FIRST (SoA), so the reading is the flat
  // walk over the whole domain — each leaf paces by its own size (4 / 8), whatever the nesting.
  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  std::vector<K> src;
  for(long i = 0; i < 16; ++i) src.push_back(kumi::tuple {(int)i, i * 1000L});
  auto v     = kwk::table(kwk::source = src, kwk::of_shape = shp);

  // The parent's byte world : the axes are the (kind, order) fact, read with the shape at the
  // read site — the flat walk over the nested shape : SoA never blocks, the last flat extent is
  // 2, the region is the whole domain's flat footprint (16 ints, then 16 aligned longs) = 192,
  // leaf 0 paces by sizeof(int) = 4, leaf 1 by sizeof(long) = 8.
  using vshp = std::remove_cvref_t<decltype(v->shape())>;
  using vaxt = kwk::__::axes_of<K, vshp, kwk::__::soa_order_t>;
  TTS_CONSTEXPR_EQUAL((vaxt::blocked<vshp>()), false);
  TTS_EQUAL((kwk::__::last_extent<vshp>()), std::size_t {2});
  TTS_EQUAL((vaxt::region_bytes<vshp>(std::size_t {16})), std::size_t {192});
  TTS_EQUAL((vaxt::step<vshp>(std::size_t {1}, sizeof(int))), std::size_t {4});
  TTS_EQUAL((vaxt::step<vshp>(std::size_t {1}, sizeof(long))), std::size_t {8});

  // Selecting a tile flattens the sub-view onto the inner group : its OWN shape is flat. The
  // axes are the product of one axis per extent of the shape (plus the field axis), so the
  // tile re-derives its OWN product over its flat shape : the field axis spliced first (SoA)
  // and two spatial axes, not the parent's five. The reading is the same plain flat walk on
  // the flat shape as on the nested one.
  auto tile  = v[ 1, 0 ];
  using tshp = std::remove_cvref_t<decltype(tile->shape())>;
  using taxt = kwk::__::axes_of<K, tshp, kwk::__::soa_order_t>;
  TTS_TYPE_IS((std::remove_cvref_t<decltype(tile->axes())>), (taxt));
  TTS_TYPE_IS((taxt),
              (kwk::__::axes_t<kwk::__::axis_<kwk::__::field_id, K>,
                               kwk::__::axis_<0, K>,
                               kwk::__::axis_<1, K>>));
  TTS_CONSTEXPR_EQUAL((taxt::blocked<tshp>()), false);
  TTS_EQUAL((taxt::step<tshp>(std::size_t {1}, sizeof(int))), std::size_t {4});

  // The re-derived axes read the tile contiguously (the flat walk), so the values are
  // unchanged.
  for(int t0 = 0; t0 < 2; ++t0)
    for(int t1 = 0; t1 < 2; ++t1)
    {
      auto const r = tile[ t0, t1 ];
      int const  e = 8 + t0 * 2 + t1;
      TTS_EQUAL((int)kumi::get<0>(r), e);
      TTS_EQUAL((long)kumi::get<1>(r), e * 1000L);
    }
};

TTS_CASE("Product kind : tiled shape get<I> field views read and write through")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, long>;

  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  std::vector<K> src;
  for(long i = 0; i < 16; ++i) src.push_back(kumi::tuple {(int)i, i * 1000L});
  auto v  = kwk::table(kwk::source = src, kwk::of_shape = shp);

  auto f0 = kwk::get<0>(v);
  auto f1 = kwk::get<1>(v);
  TTS_EQUAL(f0->size(), 16);
  TTS_EQUAL(f0->kind(), (kwk::as<int>()));
  TTS_EQUAL(f1->kind(), (kwk::as<long>()));

  // A single leaf view paces the flat walk, so every scalar lands on its own fibre.
  for(int g0 = 0; g0 < 2; ++g0)
    for(int g1 = 0; g1 < 2; ++g1)
      for(int t0 = 0; t0 < 2; ++t0)
        for(int t1 = 0; t1 < 2; ++t1)
        {
          int const e = g0 * 8 + g1 * 4 + t0 * 2 + t1;
          TTS_EQUAL((f0[ g0, g1, t0, t1 ]), e);
          TTS_EQUAL((f1[ g0, g1, t0, t1 ]), e * 1000L);
        }

  // Write through one leaf via its field view; visible in the parent record proxy.
  f1[ 0, 1, 1, 0 ] = 42L; // flat 0*8 + 1*4 + 1*2 + 0 = 6
  auto const r     = v[ 0, 1, 1, 0 ];
  TTS_EQUAL((long)kumi::get<1>(r), 42L);
};

TTS_CASE("Product kind : kwk::copy between nested-shape flat-SoA regions of the same shape")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, long>;

  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  std::vector<K> src;
  for(long i = 0; i < 16; ++i) src.push_back(kumi::tuple {(int)(i + 100), (i + 200) * 1L});

  // A nested-shape source, and an empty destination of the same shape (both flat SoA).
  auto s   = kwk::table(kwk::source = src, kwk::of_shape = shp);
  auto dst = kwk::table(kwk::as<K>(), kwk::of_shape = shp);
  kwk::copy(dst, s);

  // Every record lands on the correct grid/tile coordinate — the copy honours the bundle's
  // flat addressing, exactly like the population paths.
  for(int g0 = 0; g0 < 2; ++g0)
    for(int g1 = 0; g1 < 2; ++g1)
      for(int t0 = 0; t0 < 2; ++t0)
        for(int t1 = 0; t1 < 2; ++t1)
        {
          auto const r = dst[ g0, g1, t0, t1 ];
          int const  e = g0 * 8 + g1 * 4 + t0 * 2 + t1;
          TTS_EQUAL((int)kumi::get<0>(r), e + 100);
          TTS_EQUAL((long)kumi::get<1>(r), e + 200);
        }
};

//==================================================================================================
// Complex concrete layouts : a heterogeneous record over a 2x3 grid of 2x3 tiles, and a 3-deep
// *asymmetric* nesting. The asymmetric extents (2,3,2,2,3,2) matter : a wrong axis assignment
// cannot hide behind a self-consistent reading, so the full-coordinate round-trips against an
// independently computed flat index are a real constraint on the bundle's per-leaf address.
//==================================================================================================
TTS_CASE("Product kind : complex tiled layout (2x3 grid x 2x3 tile) with a heterogeneous record")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, long, double>; // leaves 4 + 8 + 8 bytes

  // 2x3 grid of 2x3 SoA tiles : flat axes [g0, g1, t0, t1], 36 records.
  auto shp = kwk::shape {
      2_c, 3_c, kwk::shape {2_c, 3_c}
  };

  std::vector<K> src;
  for(int i = 0; i < 36; ++i) src.push_back(kumi::tuple {i, i * 1000L, i * 0.5});
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp);
  TTS_EQUAL(v->size(), 36);

  // Flat-SoA fiber origins over the whole domain : 36 elements per leaf, so leaf 1 starts after
  // 36 * sizeof(int) and leaf 2 after that plus 36 * sizeof(long).
  TTS_EQUAL(v->topology().offset<0>(), 0u);
  TTS_EQUAL(v->topology().offset<1>(), 144u);
  TTS_EQUAL(v->topology().offset<2>(), 432u);

  // Full-coordinate reads reconstruct every record in flat C order.
  for(int g0 = 0; g0 < 2; ++g0)
    for(int g1 = 0; g1 < 3; ++g1)
      for(int t0 = 0; t0 < 2; ++t0)
        for(int t1 = 0; t1 < 3; ++t1)
        {
          auto const r = v[ g0, g1, t0, t1 ];
          int const  e = g0 * 18 + g1 * 6 + t0 * 3 + t1;
          TTS_EQUAL((int)kumi::get<0>(r), e);
          TTS_EQUAL((long)kumi::get<1>(r), e * 1000L);
          TTS_EQUAL((double)kumi::get<2>(r), e * 0.5);
        }

  // Sub-view re-anchoring on a complex tile : select tile (1,2) : 6 records, flat 30..35.
  auto tile = v[ 1, 2 ];
  TTS_EQUAL(tile->size(), 6);
  for(int t0 = 0; t0 < 2; ++t0)
    for(int t1 = 0; t1 < 3; ++t1)
    {
      auto const r = tile[ t0, t1 ];
      int const  e = 30 + t0 * 3 + t1;
      TTS_EQUAL((int)kumi::get<0>(r), e);
      TTS_EQUAL((long)kumi::get<1>(r), e * 1000L);
    }

  // Field views over the flat-SoA parent : each leaf run is contiguous over the whole domain, so
  // every scalar lands on its own fibre.
  auto f0 = kwk::get<0>(v);
  auto f1 = kwk::get<1>(v);
  auto f2 = kwk::get<2>(v);
  TTS_EQUAL(f0->kind(), (kwk::as<int>()));
  TTS_EQUAL(f1->kind(), (kwk::as<long>()));
  TTS_EQUAL(f2->kind(), (kwk::as<double>()));
  TTS_EQUAL(f2->size(), 36);
  for(int g0 = 0; g0 < 2; ++g0)
    for(int g1 = 0; g1 < 3; ++g1)
      for(int t0 = 0; t0 < 2; ++t0)
        for(int t1 = 0; t1 < 3; ++t1)
        {
          int const e = g0 * 18 + g1 * 6 + t0 * 3 + t1;
          TTS_EQUAL((f0[ g0, g1, t0, t1 ]), e);
          TTS_EQUAL((f1[ g0, g1, t0, t1 ]), e * 1000L);
          TTS_EQUAL((f2[ g0, g1, t0, t1 ]), e * 0.5);
        }

  // Write through one leaf via its field view; visible in the parent record proxy.
  f1[ 1, 2, 0, 1 ] = 42L; // flat 1 * 18 + 2 * 6 + 0 * 3 + 1 = 31
  auto const r     = v[ 1, 2, 0, 1 ];
  TTS_EQUAL((long)kumi::get<1>(r), 42L);

  // Write-through on the sub-view aliases the parent.
  kumi::get<2>(tile[ 1, 2 ]) = -9.0; // flat 35
  TTS_EQUAL((double)kumi::get<2>(v[ 1, 2, 1, 2 ]), -9.0);

  // Physical flat-SoA layout : leaf 0's 36 ints, then leaf 1's 36 longs at byte 144, then leaf
  // 2's 36 doubles at byte 432 — the field runs span the whole domain, tiles included.
  auto const* b = reinterpret_cast<unsigned char const*>(v->storage().data());
  TTS_EQUAL(*reinterpret_cast<int const*>(b), 0);
  TTS_EQUAL(*reinterpret_cast<long const*>(b + 144), 0L);
  TTS_EQUAL(*reinterpret_cast<double const*>(b + 432), 0.0);
};

TTS_CASE("Product kind : 3-deep asymmetric nested tiles with a heterogeneous record")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, long>; // leaves 4 + 8 bytes

  // 3-deep : a 2x3 grid of 2x2 grids of 3x2 SoA tiles. The inner product chain {2,2,{3,2}} is
  // the tile (24 elements); the flat axes are [g0, g1, a0, a1, b0, b1], 144 records.
  auto shp = kwk::shape {
      2_c, 3_c, kwk::shape {2_c, 2_c, kwk::shape {3_c, 2_c}}
  };

  std::vector<K> src;
  for(long i = 0; i < 144; ++i) src.push_back(kumi::tuple {(int)i, i * 100L});
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp);
  TTS_EQUAL(v->size(), 144);

  // Flat-SoA fiber origins over the whole domain : leaf 1's origin is after all 144 ints
  // (144 * sizeof(int) = 576, already aligned to 8).
  TTS_EQUAL(v->topology().offset<0>(), 0u);
  TTS_EQUAL(v->topology().offset<1>(), 576u);

  // Full-coordinate reads reconstruct every record in flat C order.
  for(int g0 = 0; g0 < 2; ++g0)
    for(int g1 = 0; g1 < 3; ++g1)
      for(int a0 = 0; a0 < 2; ++a0)
        for(int a1 = 0; a1 < 2; ++a1)
          for(int b0 = 0; b0 < 3; ++b0)
            for(int b1 = 0; b1 < 2; ++b1)
            {
              auto const r = v[ g0, g1, a0, a1, b0, b1 ];
              int const  e = g0 * 72 + g1 * 24 + a0 * 12 + a1 * 6 + b0 * 2 + b1;
              TTS_EQUAL((int)kumi::get<0>(r), e);
              TTS_EQUAL((long)kumi::get<1>(r), e * 100L);
            }

  // Field views over a 3-deep shape pace the flat walk — the leaf's own size, ONE projected
  // number regardless of the nesting depth.
  auto f0 = kwk::get<0>(v);
  auto f1 = kwk::get<1>(v);
  TTS_EQUAL(f0->size(), 144);
  TTS_EQUAL(f1->kind(), (kwk::as<long>()));
  // The field view is the BARE FIBER of the leaf's element at origin 0, carrying the field's leaf
  // index, and it keeps the parent's axes whole — the flat walk (SoA never blocks, whatever the
  // nesting depth) and the leaf's own per-element step (the leaf's sizeof, threaded into `step`)
  // — one descriptor, at any depth.
  using f0topo = std::remove_cvref_t<decltype(f0->topology())>;
  using f1topo = std::remove_cvref_t<decltype(f1->topology())>;
  TTS_TYPE_IS((f0topo), (kwk::fiber_t<int, 0, 0>));
  TTS_TYPE_IS((f1topo), (kwk::fiber_t<long, 0, 1>));
  // The byte world the field view keeps is the PARENT's axes whole : one value, the same for
  // every field — pinned through the field view's own axes (read with its own shape), the leaf's
  // own size completing the byte formula.
  using f0axt = std::remove_cvref_t<decltype(f0->axes())>;
  using f1axt = std::remove_cvref_t<decltype(f1->axes())>;
  using f0sht = std::remove_cvref_t<decltype(f0->shape())>;
  using f1sht = std::remove_cvref_t<decltype(f1->shape())>;
  TTS_TYPE_IS((f0axt), (f1axt));
  TTS_CONSTEXPR_EQUAL((f0axt::blocked<f0sht>()), false);
  TTS_EQUAL((kwk::__::last_extent<f0sht>()), std::size_t {2});
  TTS_EQUAL((f0axt::region_bytes<f0sht>(std::size_t {144})), std::size_t {1728});
  TTS_EQUAL((f0axt::step<f0sht>(std::size_t {1}, sizeof(int))), std::size_t {4});
  TTS_EQUAL((f0axt::step<f0sht>(std::size_t {1}, sizeof(long))), std::size_t {8});
  // The f1 view reads the same flat facts with its own shape.
  TTS_EQUAL((f1axt::step<f1sht>(std::size_t {1}, sizeof(long))), std::size_t {8});
  for(int g0 = 0; g0 < 2; ++g0)
    for(int g1 = 0; g1 < 3; ++g1)
      for(int a0 = 0; a0 < 2; ++a0)
        for(int a1 = 0; a1 < 2; ++a1)
          for(int b0 = 0; b0 < 3; ++b0)
            for(int b1 = 0; b1 < 2; ++b1)
            {
              int const e = g0 * 72 + g1 * 24 + a0 * 12 + a1 * 6 + b0 * 2 + b1;
              TTS_EQUAL((f0[ g0, g1, a0, a1, b0, b1 ]), e);
              TTS_EQUAL((f1[ g0, g1, a0, a1, b0, b1 ]), e * 100L);
            }

  // Write through a leaf view deep in the grid; visible in the parent record proxy.
  f1[ 1, 2, 1, 1, 2, 1 ] = 7L; // flat 143
  TTS_EQUAL((long)kumi::get<1>(v[ 1, 2, 1, 1, 2, 1 ]), 7L);
  f1[ 1, 2, 1, 1, 2, 1 ] = 143 * 100L;

  // Partially indexing a field view that reaches the inner group flattens it : f1[1, 2] starts at
  // flat element 1 * 72 + 2 * 24 = 120 and is the contiguous 24-long leaf block (inner shape
  // {2, 2, 3, 2}, element strides {12, 6, 2, 1}).
  auto f1v               = f1[ 1, 2 ];
  TTS_EQUAL(f1v->size(), 24u);
  for(int a0 = 0; a0 < 2; ++a0)
    for(int a1 = 0; a1 < 2; ++a1)
      for(int b0 = 0; b0 < 3; ++b0)
        for(int b1 = 0; b1 < 2; ++b1)
          TTS_EQUAL((f1v[ a0, a1, b0, b1 ]), (120 + a0 * 12 + a1 * 6 + b0 * 2 + b1) * 100L);
};
