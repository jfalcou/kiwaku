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
//==================================================================================================
TTS_CASE("Product kind : a nested shape in SoA populates and reads layout-agnostically")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, long long>;

  // A 2x2 grid of 2x2 tiles : flat axes [g0, g1, t0, t1], 16 records.
  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };

  std::vector<K> src;
  for(long long i = 0; i < 16; ++i) src.push_back(kumi::tuple {(int)i, i * 1000LL});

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
          TTS_EQUAL((long long)kumi::get<1>(r), e * 1000LL);
        }

  // Physical flat-SoA layout : leaf 0's 16 ints, then leaf 1's 16 longs at the aligned origin
  // 16 * sizeof(int) = 64 — the field runs span the WHOLE domain, tiles included.
  auto const* b = reinterpret_cast<unsigned char const*>(v->storage().data());
  TTS_EQUAL(*reinterpret_cast<int const*>(b), 0);                   // flat 0 : leaf0 elem (0,0)
  TTS_EQUAL(*reinterpret_cast<int const*>(b + sizeof(int)), 1);     // flat 1 : leaf0 elem (0,1)
  TTS_EQUAL(*reinterpret_cast<int const*>(b + 2 * sizeof(int)), 2); // flat 2 : leaf0 elem (1,0)
  TTS_EQUAL(*reinterpret_cast<long long const*>(b + 64), 0LL);      // leaf1 elem (0,0)
  TTS_EQUAL(*reinterpret_cast<long long const*>(b + 72), 1000LL);   // leaf1 elem (0,1)
};

TTS_CASE("Product kind : tiled shape sub-view re-anchors to the selected tile")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, long long>;

  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  std::vector<K> src;
  for(long long i = 0; i < 16; ++i) src.push_back(kumi::tuple {(int)i, i * 1000LL});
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
      TTS_EQUAL((long long)kumi::get<1>(r), e * 1000LL);
    }

  // Write-through on the sub-view aliases the parent.
  auto r0          = tile[ 0, 1 ];
  kumi::get<0>(r0) = -1;
  auto const rp    = v[ 1, 0, 0, 1 ];
  TTS_EQUAL((int)kumi::get<0>(rp), -1);
};

TTS_CASE("Product kind : a tile sub-view reads flat, the axes identity only")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, long long>; // leaves 4 + 8 bytes

  // A 2x2 grid of 2x2 tiles : the record axis is spliced FIRST (SoA), so the reading is the flat
  // walk over the whole domain — each leaf paces by its own size (4 / 8), whatever the nesting.
  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  std::vector<K> src;
  for(long long i = 0; i < 16; ++i) src.push_back(kumi::tuple {(int)i, i * 1000LL});
  auto v     = kwk::table(kwk::source = src, kwk::of_shape = shp);

  // The parent's byte world : the spatial axes are identity only — the byte readout is the
  // trivialization's flat walk (the soa interleaving, W = the whole domain) over the nested shape.
  using vshp = std::remove_cvref_t<decltype(v->shape())>;
  using vaxt = kwk::__::as_axes_t<vshp>;
  // The parent's spatial axes : one per flat extent (identity only) — four axes, no field axis.
  TTS_TYPE_IS(
      (vaxt),
      (kwk::__::
           axes_t<kwk::__::axis_<0>, kwk::__::axis_<1>, kwk::__::axis_<2>, kwk::__::axis_<3>>));
  TTS_CONSTEXPR_EQUAL((kwk::__::blocked_v<kwk::soa, vshp>), false);
  // The shape's own tiling fact (independent of the arrangement) : the innermost tiling level is
  // the 2x2 tile (4 elements) — the aosoa interleaving's block length.
  TTS_EQUAL((kwk::aosoa {}(vshp {})), std::size_t {4});
  TTS_EQUAL((kwk::__::region_bytes<K, kwk::soa, vshp>(v->shape(),
                                                      static_cast<std::size_t>(v->shape().size()))),
            std::size_t {192});
  TTS_EQUAL((kwk::__::step<K, 0, kwk::soa, vshp>(v->shape(), std::size_t {1})), std::size_t {4});
  TTS_EQUAL((kwk::__::step<K, 1, kwk::soa, vshp>(v->shape(), std::size_t {1})), std::size_t {8});

  // Selecting a tile flattens the sub-view onto the inner group : its OWN shape is flat. The
  // spatial axes are one per flat extent (identity only — no field axis, the leaf identity rides
  // the topology).
  auto tile  = v[ 1, 0 ];
  using tshp = std::remove_cvref_t<decltype(tile->shape())>;
  using taxt = kwk::__::as_axes_t<tshp>;

  TTS_TYPE_IS((std::remove_cvref_t<decltype(tile->axes())>), (taxt));
  TTS_TYPE_IS((taxt), (kwk::__::axes_t<kwk::__::axis_<0>, kwk::__::axis_<1>>));
  TTS_CONSTEXPR_EQUAL((kwk::__::blocked_v<kwk::soa, tshp>), false); // W = count
  TTS_EQUAL((kwk::__::step<K, 0, kwk::soa, tshp>(tile->shape(), std::size_t {1})), std::size_t {4});

  // The re-derived axes read the tile contiguously (the flat walk), so the values are
  // unchanged.
  for(int t0 = 0; t0 < 2; ++t0)
    for(int t1 = 0; t1 < 2; ++t1)
    {
      auto const r = tile[ t0, t1 ];
      int const  e = 8 + t0 * 2 + t1;
      TTS_EQUAL((int)kumi::get<0>(r), e);
      TTS_EQUAL((long long)kumi::get<1>(r), e * 1000LL);
    }
};

TTS_CASE("Product kind : tiled shape get<I> field views read and write through")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, long long>;

  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  std::vector<K> src;
  for(long long i = 0; i < 16; ++i) src.push_back(kumi::tuple {(int)i, i * 1000LL});
  auto v  = kwk::table(kwk::source = src, kwk::of_shape = shp);

  auto f0 = kwk::get<0>(v);
  auto f1 = kwk::get<1>(v);
  TTS_EQUAL(f0->size(), 16);
  TTS_EQUAL(f0->kind(), (kwk::as<int>()));
  TTS_EQUAL(f1->kind(), (kwk::as<long long>()));

  // A single leaf view paces the flat walk, so every scalar lands on its own fibre.
  for(int g0 = 0; g0 < 2; ++g0)
    for(int g1 = 0; g1 < 2; ++g1)
      for(int t0 = 0; t0 < 2; ++t0)
        for(int t1 = 0; t1 < 2; ++t1)
        {
          int const e = g0 * 8 + g1 * 4 + t0 * 2 + t1;
          TTS_EQUAL((f0[ g0, g1, t0, t1 ]), e);
          TTS_EQUAL((f1[ g0, g1, t0, t1 ]), e * 1000LL);
        }

  // Write through one leaf via its field view; visible in the parent record proxy.
  f1[ 0, 1, 1, 0 ] = 42LL; // flat 0*8 + 1*4 + 1*2 + 0 = 6
  auto const r     = v[ 0, 1, 1, 0 ];
  TTS_EQUAL((long long)kumi::get<1>(r), 42LL);
};

TTS_CASE("Product kind : kwk::copy between nested-shape flat-SoA regions of the same shape")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, long long>;

  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  std::vector<K> src;
  for(long long i = 0; i < 16; ++i) src.push_back(kumi::tuple {(int)(i + 100), (i + 200) * 1LL});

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
          TTS_EQUAL((long long)kumi::get<1>(r), e + 200);
        }
};

//==================================================================================================
// Complex concrete layouts : a heterogeneous record over a 2x3 grid of 2x3 tiles, and a 3-deep
// *asymmetric* nesting. The asymmetric extents (2,3,2,2,3,2) matter : a wrong axis assignment
//==================================================================================================
TTS_CASE("Product kind : complex tiled layout (2x3 grid x 2x3 tile) with a heterogeneous record")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, long long, double>; // leaves 4 + 8 + 8 bytes

  // 2x3 grid of 2x3 SoA tiles : flat axes [g0, g1, t0, t1], 36 records.
  auto shp = kwk::shape {
      2_c, 3_c, kwk::shape {2_c, 3_c}
  };

  std::vector<K> src;
  for(int i = 0; i < 36; ++i) src.push_back(kumi::tuple {i, i * 1000LL, i * 0.5});
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp);
  TTS_EQUAL(v->size(), 36);

  // Flat-SoA fiber origins over the whole domain : 36 elements per leaf, so leaf 1 starts after
  // 36 * sizeof(int) and leaf 2 after that plus 36 * sizeof(long long).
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
          TTS_EQUAL((long long)kumi::get<1>(r), e * 1000LL);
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
      TTS_EQUAL((long long)kumi::get<1>(r), e * 1000LL);
    }

  // Field views over the flat-SoA parent : each leaf run is contiguous over the whole domain, so
  // every scalar lands on its own fibre.
  auto f0 = kwk::get<0>(v);
  auto f1 = kwk::get<1>(v);
  auto f2 = kwk::get<2>(v);
  TTS_EQUAL(f0->kind(), (kwk::as<int>()));
  TTS_EQUAL(f1->kind(), (kwk::as<long long>()));
  TTS_EQUAL(f2->kind(), (kwk::as<double>()));
  TTS_EQUAL(f2->size(), 36);
  for(int g0 = 0; g0 < 2; ++g0)
    for(int g1 = 0; g1 < 3; ++g1)
      for(int t0 = 0; t0 < 2; ++t0)
        for(int t1 = 0; t1 < 3; ++t1)
        {
          int const e = g0 * 18 + g1 * 6 + t0 * 3 + t1;
          TTS_EQUAL((f0[ g0, g1, t0, t1 ]), e);
          TTS_EQUAL((f1[ g0, g1, t0, t1 ]), e * 1000LL);
          TTS_EQUAL((f2[ g0, g1, t0, t1 ]), e * 0.5);
        }

  // Write through one leaf via its field view; visible in the parent record proxy.
  f1[ 1, 2, 0, 1 ] = 42LL; // flat 1 * 18 + 2 * 6 + 0 * 3 + 1 = 31
  auto const r     = v[ 1, 2, 0, 1 ];
  TTS_EQUAL((long long)kumi::get<1>(r), 42LL);

  // Write-through on the sub-view aliases the parent.
  kumi::get<2>(tile[ 1, 2 ]) = -9.0; // flat 35
  TTS_EQUAL((double)kumi::get<2>(v[ 1, 2, 1, 2 ]), -9.0);

  // Physical flat-SoA layout : leaf 0's 36 ints, then leaf 1's 36 longs at byte 144, then leaf
  // 2's 36 doubles at byte 432 — the field runs span the whole domain, tiles included.
  auto const* b = reinterpret_cast<unsigned char const*>(v->storage().data());
  TTS_EQUAL(*reinterpret_cast<int const*>(b), 0);
  TTS_EQUAL(*reinterpret_cast<long long const*>(b + 144), 0LL);
  TTS_EQUAL(*reinterpret_cast<double const*>(b + 432), 0.0);
};

TTS_CASE("Product kind : 3-deep asymmetric nested tiles with a heterogeneous record")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, long long>; // leaves 4 + 8 bytes

  // 3-deep : a 2x3 grid of 2x2 grids of 3x2 SoA tiles. The inner product chain {2,2,{3,2}} is
  // the tile (24 elements); the flat axes are [g0, g1, a0, a1, b0, b1], 144 records.
  auto shp = kwk::shape {
      2_c, 3_c, kwk::shape {2_c, 2_c, kwk::shape {3_c, 2_c}}
  };

  std::vector<K> src;
  for(long long i = 0; i < 144; ++i) src.push_back(kumi::tuple {(int)i, i * 100LL});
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
              TTS_EQUAL((long long)kumi::get<1>(r), e * 100LL);
            }

  // Field views over a 3-deep shape pace the flat walk — the leaf's own size, ONE projected
  // number regardless of the nesting depth.
  auto f0 = kwk::get<0>(v);
  auto f1 = kwk::get<1>(v);
  TTS_EQUAL(f0->size(), 144);
  TTS_EQUAL(f1->kind(), (kwk::as<long long>()));
  // The field view is the BARE FIBER of the leaf's element at origin 0 : it carries no parent
  // geometry — the parent's readout is the view's projected stride (the SoA flat walk here).
  using f0topo = std::remove_cvref_t<decltype(f0->topology())>;
  using f1topo = std::remove_cvref_t<decltype(f1->topology())>;
  TTS_TYPE_IS((f0topo), (kwk::__::fiber_t<int, 0>));
  TTS_TYPE_IS((f1topo), (kwk::__::fiber_t<long long, 0>));
  // The spatial axes the field view keeps are the PARENT's, whole : one value, the same for every
  // field.
  using f0axt = std::remove_cvref_t<decltype(f0->axes())>;
  using f1axt = std::remove_cvref_t<decltype(f1->axes())>;
  using f0sht = std::remove_cvref_t<decltype(f0->shape())>;
  using f1sht = std::remove_cvref_t<decltype(f1->shape())>;
  TTS_TYPE_IS((f0axt), (f1axt));
  TTS_CONSTEXPR_EQUAL((kwk::__::blocked_v<kwk::soa, f0sht>), false); // W = count
  // The shape's own tiling fact : the innermost tiling level is the 3x2 tile (6 elements).
  TTS_EQUAL((kwk::aosoa {}(f0sht {})), std::size_t {6});
  TTS_EQUAL((kwk::__::region_bytes<K, kwk::soa, f0sht>(
                f0->shape(), static_cast<std::size_t>(f0->shape().size()))),
            std::size_t {1728});
  TTS_EQUAL((kwk::__::step<K, 0, kwk::soa, f0sht>(f0->shape(), std::size_t {1})), std::size_t {4});
  TTS_EQUAL((kwk::__::step<K, 1, kwk::soa, f0sht>(f0->shape(), std::size_t {1})), std::size_t {8});
  // The f1 view reads the same flat facts with its own shape.
  TTS_EQUAL((kwk::__::step<K, 1, kwk::soa, f1sht>(f1->shape(), std::size_t {1})), std::size_t {8});
  for(int g0 = 0; g0 < 2; ++g0)
    for(int g1 = 0; g1 < 3; ++g1)
      for(int a0 = 0; a0 < 2; ++a0)
        for(int a1 = 0; a1 < 2; ++a1)
          for(int b0 = 0; b0 < 3; ++b0)
            for(int b1 = 0; b1 < 2; ++b1)
            {
              int const e = g0 * 72 + g1 * 24 + a0 * 12 + a1 * 6 + b0 * 2 + b1;
              TTS_EQUAL((f0[ g0, g1, a0, a1, b0, b1 ]), e);
              TTS_EQUAL((f1[ g0, g1, a0, a1, b0, b1 ]), e * 100LL);
            }

  // Write through a leaf view deep in the grid; visible in the parent record proxy.
  f1[ 1, 2, 1, 1, 2, 1 ] = 7LL; // flat 143
  TTS_EQUAL((long long)kumi::get<1>(v[ 1, 2, 1, 1, 2, 1 ]), 7LL);
  f1[ 1, 2, 1, 1, 2, 1 ] = 143 * 100LL;

  // Partially indexing a field view that reaches the inner group flattens it : f1[1, 2] starts at
  // flat element 1 * 72 + 2 * 24 = 120 and is the contiguous 24-long leaf block (inner shape
  auto f1v               = f1[ 1, 2 ];
  TTS_EQUAL(f1v->size(), kwk::config::size_type {24});
  for(int a0 = 0; a0 < 2; ++a0)
    for(int a1 = 0; a1 < 2; ++a1)
      for(int b0 = 0; b0 < 3; ++b0)
        for(int b1 = 0; b1 < 2; ++b1)
          TTS_EQUAL((f1v[ a0, a1, b0, b1 ]), (120 + a0 * 12 + a1 * 6 + b0 * 2 + b1) * 100LL);
};
