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
// Weird combinations : uneven (padded) scalar sizes, sliced field views, and cross-layout copies.
// These stress the single per-leaf address rule with records whose leaves force real alignment
// gaps (1/4/8-byte mix) and views that cut across grid/tile axes. Every expectation is an
// independent recomputation of the flat element index and the per-leaf byte address. (Labeled
// record kinds over tiled shapes live in structured/record.cpp.)
//==================================================================================================

TTS_CASE("Weird record : flat SoA pads the leaf blocks, strided slicing re-bases per leaf")
{
  using namespace kwk::literals;
  using K          = kumi::tuple<double, int, char, int>; // sizes 8 + 4 + 1 + 4, record R = 24

  int const      n = 8;
  std::vector<K> src;
  for(int i = 0; i < n; ++i)
    src.push_back(kumi::tuple {i * 1.5, i * 100, static_cast<char>(i % 5), i + 7});

  // Flat SoA : each leaf block is padded to its own alignment : double[0..64) int[64..96)
  // char[96..104) int[104..136).
  auto soa = kwk::table(kwk::source = src, kwk::shape {8_c});
  TTS_EQUAL(soa->size(), 8u);
  TTS_EQUAL(soa->topology().offset<0>(), 0u);
  TTS_EQUAL(soa->topology().offset<1>(), 64u);
  TTS_EQUAL(soa->topology().offset<2>(), 96u);
  TTS_EQUAL(soa->topology().offset<3>(), 104u);

  // Strided slice (step 2 from 1) : elements 1, 3, 5, 7 — each fiber re-bases by ONE element of
  // its own size, then paces by two.
  auto s = soa[ kwk::slicer {1, 8, 2} ];
  TTS_EQUAL(s->size(), 4u);
  for(int i = 0; i < 4; ++i)
  {
    int const  e = 1 + 2 * i;
    auto const r = s[ i ];
    TTS_EQUAL(kumi::get<0>(r), e * 1.5);
    TTS_EQUAL(kumi::get<1>(r), e * 100);
    TTS_EQUAL(kumi::get<2>(r), static_cast<char>(e % 5));
    TTS_EQUAL(kumi::get<3>(r), e + 7);
  }

  // Two-dimensional strided slice : row kept, column stepped — element 4i + 1 + 2j.
  auto m  = kwk::table(kwk::source = src, kwk::shape {2_c, 4_c});
  auto ms = m[ kwk::slicer {0, 2, 1}, kwk::slicer {1, 4, 2} ];
  TTS_EQUAL(ms->size(), 4u);
  for(int i = 0; i < 2; ++i)
    for(int j = 0; j < 2; ++j)
    {
      int const  e = 4 * i + 1 + 2 * j;
      auto const r = ms[ i, j ];
      TTS_EQUAL(kumi::get<0>(r), e * 1.5);
      TTS_EQUAL(kumi::get<3>(r), e + 7);
    }

  // Physical layout : the padded blocks sit at the aligned running-sum origins.
  auto const* b = reinterpret_cast<unsigned char const*>(soa->storage().data());
  TTS_EQUAL(*reinterpret_cast<double const*>(b), 0.0);
  TTS_EQUAL(*reinterpret_cast<double const*>(b + 8), 1.5);
  TTS_EQUAL(*reinterpret_cast<int const*>(b + 64), 0);
  TTS_EQUAL(b[ 96 ], 0);
  TTS_EQUAL(*reinterpret_cast<int const*>(b + 104), 7);
  TTS_EQUAL(*reinterpret_cast<int const*>(b + 108), 8);
};

TTS_CASE("Weird record : flat AoS interleaves the padded record, slicing paces by the record")
{
  using namespace kwk::literals;
  using K =
      kumi::tuple<double, int, char, int>; // in-record : double@0 int@8 char@12 int@16, R = 24

  int const      n = 8;
  std::vector<K> src;
  for(int i = 0; i < n; ++i)
    src.push_back(kumi::tuple {i * 1.5, i * 100, static_cast<char>(i % 5), i + 7});

  auto aos = kwk::table(kwk::source = src, kwk::shape {8_c}, kwk::storage_order = kwk::aos_order);
  TTS_EQUAL(aos->size(), 8u);

  // In-record aligned prefixes, unscaled.
  TTS_EQUAL(aos->topology().offset<0>(), 0u);
  TTS_EQUAL(aos->topology().offset<1>(), 8u);
  TTS_EQUAL(aos->topology().offset<2>(), 12u);
  TTS_EQUAL(aos->topology().offset<3>(), 16u);

  // Strided slice : every fiber re-bases by ONE record (24 bytes), then paces by two records.
  auto s = aos[ kwk::slicer {1, 8, 2} ];
  TTS_EQUAL(s->size(), 4u);
  for(int i = 0; i < 4; ++i)
  {
    int const  e = 1 + 2 * i;
    auto const r = s[ i ];
    TTS_EQUAL(kumi::get<0>(r), e * 1.5);
    TTS_EQUAL(kumi::get<1>(r), e * 100);
    TTS_EQUAL(kumi::get<2>(r), static_cast<char>(e % 5));
    TTS_EQUAL(kumi::get<3>(r), e + 7);
  }

  // Physical layout : record e at byte 24e, leaves at their in-record offsets.
  auto const* b = reinterpret_cast<unsigned char const*>(aos->storage().data());
  TTS_EQUAL(*reinterpret_cast<double const*>(b), 0.0);
  TTS_EQUAL(*reinterpret_cast<int const*>(b + 8), 0);
  TTS_EQUAL(b[ 12 ], 0);
  TTS_EQUAL(*reinterpret_cast<int const*>(b + 16), 7);
  TTS_EQUAL(*reinterpret_cast<double const*>(b + 24), 1.5);
  TTS_EQUAL(*reinterpret_cast<int const*>(b + 24 + 8), 100);
  TTS_EQUAL(b[ 24 + 12 ], 1);
  TTS_EQUAL(*reinterpret_cast<int const*>(b + 24 + 16), 8);
};

TTS_CASE("Weird record : SoA over a nested shape reads flat, grid/tile slices re-anchor per leaf")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<double, int, char, int>; // sizes 8 + 4 + 1 + 4

  // 2x3 grid of 4x2 tiles : flat axes [g0, g1, t0, t1] of extents [2, 3, 4, 2] (C order),
  // 48 records. The record axis is spliced FIRST (SoA), so the reading is the flat SoA over the
  // WHOLE domain : 48 elements per leaf — double[0..384) int[384..576) char[576..624)
  // int[624..816).
  auto shp = kwk::shape {
      2_c, 3_c, kwk::shape {4_c, 2_c}
  };
  std::vector<K> src;
  for(int i = 0; i < 48; ++i)
    src.push_back(kumi::tuple {i * 1.5, i * 100, static_cast<char>(i % 5), i + 7});
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp);
  TTS_EQUAL(v->size(), 48u);
  TTS_EQUAL(v->topology().offset<0>(), 0u);
  TTS_EQUAL(v->topology().offset<1>(), 384u);
  TTS_EQUAL(v->topology().offset<2>(), 576u);
  TTS_EQUAL(v->topology().offset<3>(), 624u);

  // Full-coordinate reads : flat C element e = g0*24 + g1*8 + t0*2 + t1.
  for(int g0 = 0; g0 < 2; ++g0)
    for(int g1 = 0; g1 < 3; ++g1)
      for(int t0 = 0; t0 < 4; ++t0)
        for(int t1 = 0; t1 < 2; ++t1)
        {
          int const  e = g0 * 24 + g1 * 8 + t0 * 2 + t1;
          auto const r = v[ g0, g1, t0, t1 ];
          TTS_EQUAL(kumi::get<0>(r), e * 1.5);
          TTS_EQUAL(kumi::get<1>(r), e * 100);
          TTS_EQUAL(kumi::get<2>(r), static_cast<char>(e % 5));
          TTS_EQUAL(kumi::get<3>(r), e + 7);
        }

  // Physical flat-SoA layout : the field runs span the whole domain — double at 8e, int at
  // 384 + 4e, char at 576 + e, int at 624 + 4e.
  auto const* b = reinterpret_cast<unsigned char const*>(v->storage().data());
  TTS_EQUAL(*reinterpret_cast<double const*>(b), 0.0);
  TTS_EQUAL(*reinterpret_cast<int const*>(b + 384), 0);
  TTS_EQUAL(b[ 576 ], 0);
  TTS_EQUAL(*reinterpret_cast<int const*>(b + 624), 7);
  TTS_EQUAL(*reinterpret_cast<int const*>(b + 628), 8);
  TTS_EQUAL(*reinterpret_cast<int const*>(b + 412), 700);     // element 7's int leaf 1 : 384 + 4*7
  TTS_EQUAL(b[ 583 ], 2);                                     // element 7's char        : 576 + 7
  TTS_EQUAL(*reinterpret_cast<double const*>(b + 64), 12.0);  // element 8
  TTS_EQUAL(*reinterpret_cast<double const*>(b + 192), 36.0); // element 24

  // Tile sub-view : tile (1,2) holds elements 40..47.
  auto tile = v[ 1, 2 ];
  TTS_EQUAL(tile->size(), 8u);
  auto const r43 = tile[ 1, 1 ];
  TTS_EQUAL(kumi::get<0>(r43), 64.5);
  TTS_EQUAL(kumi::get<1>(r43), 4300);
  TTS_EQUAL(kumi::get<2>(r43), 3);
  TTS_EQUAL(kumi::get<3>(r43), 50);

  // Field views over the full nested shape : the leaf runs are contiguous over the whole domain,
  // so each scalar lands on its own fibre.
  auto f1 = kwk::get<1>(v);
  TTS_EQUAL(f1->kind(), (kwk::as<int>()));
  TTS_EQUAL((f1[ 1, 2, 1, 1 ]), 4300);
  TTS_EQUAL((f1[ 0, 1, 3, 0 ]), 1400);

  // Sliced field view down to ONE tile : the tile's leaf block is contiguous, so the view paces
  // by the leaf size (4), not the product byte sum — elements 40..47.
  auto f1v = f1[ 1, 2 ];
  TTS_EQUAL(f1v->size(), 8u);
  for(int t0 = 0; t0 < 4; ++t0)
    for(int t1 = 0; t1 < 2; ++t1) TTS_EQUAL((f1v[ t0, t1 ]), (40 + 2 * t0 + t1) * 100);

  // Field view sliced across the grid (the leaf run is contiguous) : row 0 = 3 tiles, 24
  // elements.
  auto f1g = f1[ 0 ];
  TTS_EQUAL(f1g->size(), 24u);
  TTS_EQUAL((f1g[ 1, 0, 1 ]), 900);
  TTS_EQUAL((f1g[ 2, 3, 1 ]), 2300);

  // Field view OF a tile sub-view : the sub-view is flat, so the leaf view paces by the leaf size.
  auto ft = kwk::get<1>(tile);
  TTS_EQUAL((ft[ 1, 0 ]), 4200);
  TTS_EQUAL((ft[ 0, 1 ]), 4100);

  // Write through the tile sub-view and the sliced field view; both alias the parent.
  kumi::get<3>(tile[ 0, 0 ]) = -1;
  TTS_EQUAL(kumi::get<3>(v[ 1, 2, 0, 0 ]), -1);
  f1v[ 1, 0 ] = -2;
  TTS_EQUAL(kumi::get<1>(v[ 1, 2, 1, 0 ]), -2);
  TTS_EQUAL((f1[ 1, 2, 1, 0 ]), -2);
};

TTS_CASE("Weird SoAoS : 3-deep tiled interleaved shape keeps the padded record, Fortran domain")
{
  using namespace kwk::literals;
  using K =
      kumi::tuple<double, int, char, int>; // in-record : double@0 int@8 char@12 int@16, R = 24

  // 3-deep : 2x2 grid of 3x2 grids of 2x2 interleaved-record tiles. Flat axes [g0, g1, a0, a1,
  // b0, b1] of extents [2, 2, 3, 2, 2, 2], 96 records, Fortran strides [1, 2, 4, 12, 24, 48].
  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {3_c, 2_c, kwk::shape {2_c, 2_c}}
  };
  std::vector<K> src;
  for(int i = 0; i < 96; ++i)
    src.push_back(kumi::tuple {i * 2.5, i * 10, static_cast<char>(i % 7), i + 3});
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::aos_order);
  TTS_EQUAL(v->size(), 96u);

  // Unscaled in-record origins, whatever the tiling depth.
  TTS_EQUAL(v->topology().offset<0>(), 0u);
  TTS_EQUAL(v->topology().offset<1>(), 8u);
  TTS_EQUAL(v->topology().offset<2>(), 12u);
  TTS_EQUAL(v->topology().offset<3>(), 16u);

  // Full-coordinate reads : Fortran flat element e = g0 + 2g1 + 4a0 + 12a1 + 24b0 + 48b1.
  for(int g0 = 0; g0 < 2; ++g0)
    for(int g1 = 0; g1 < 2; ++g1)
      for(int a0 = 0; a0 < 3; ++a0)
        for(int a1 = 0; a1 < 2; ++a1)
          for(int b0 = 0; b0 < 2; ++b0)
            for(int b1 = 0; b1 < 2; ++b1)
            {
              int const  e = g0 + 2 * g1 + 4 * a0 + 12 * a1 + 24 * b0 + 48 * b1;
              auto const r = v[ g0, g1, a0, a1, b0, b1 ];
              TTS_EQUAL(kumi::get<0>(r), e * 2.5);
              TTS_EQUAL(kumi::get<1>(r), e * 10);
              TTS_EQUAL(kumi::get<2>(r), static_cast<char>(e % 7));
              TTS_EQUAL(kumi::get<3>(r), e + 3);
            }

  // Physical layout : record e at byte 24e, leaves at the in-record offsets.
  auto const* b = reinterpret_cast<unsigned char const*>(v->storage().data());
  TTS_EQUAL(*reinterpret_cast<double const*>(b), 0.0);
  TTS_EQUAL(*reinterpret_cast<int const*>(b + 8), 0);
  TTS_EQUAL(b[ 12 ], 0);
  TTS_EQUAL(*reinterpret_cast<int const*>(b + 16), 3);
  TTS_EQUAL(*reinterpret_cast<double const*>(b + 24), 2.5);
  TTS_EQUAL(*reinterpret_cast<int const*>(b + 32), 10);
  TTS_EQUAL(b[ 36 ], 1);
  TTS_EQUAL(*reinterpret_cast<double const*>(b + 48), 5.0);

  // Deep tile sub-view : v[1,1] starts at element 3, inner shape {3, 2, {2, 2}}.
  auto tile = v[ 1, 1 ];
  TTS_EQUAL(tile->size(), 24u);
  auto const r3 = tile[ 0, 0, 0, 0 ];
  TTS_EQUAL(kumi::get<0>(r3), 7.5);
  TTS_EQUAL(kumi::get<3>(r3), 6);
  auto const r95 = tile[ 2, 1, 1, 1 ];
  TTS_EQUAL(kumi::get<0>(r95), 237.5);
  TTS_EQUAL(kumi::get<1>(r95), 950);
  TTS_EQUAL(kumi::get<2>(r95), 4);
  TTS_EQUAL(kumi::get<3>(r95), 98);

  // Field views pace every axis by the record size.
  auto f2 = kwk::get<2>(v);
  TTS_EQUAL(f2->kind(), (kwk::as<char>()));
  TTS_EQUAL((f2[ 1, 1, 0, 0, 0, 0 ]), 3);
  TTS_EQUAL((f2[ 0, 0, 2, 1, 1, 1 ]), 1);

  // Sliced field view : the char block of tile (1,1), elements 3, 7, 11, ... (step 4 in a0).
  auto f2v = f2[ 1, 1 ];
  TTS_EQUAL(f2v->size(), 24u);
  for(int a0 = 0; a0 < 3; ++a0)
    for(int a1 = 0; a1 < 2; ++a1)
      for(int b0 = 0; b0 < 2; ++b0)
        for(int b1 = 0; b1 < 2; ++b1)
          TTS_EQUAL((f2v[ a0, a1, b0, b1 ]),
                    static_cast<char>((3 + 4 * a0 + 12 * a1 + 24 * b0 + 48 * b1) % 7));

  // Write through the sliced field view and through the nested proxy; both alias the records.
  f2v[ 1, 0, 0, 0 ] = 9; // element 7
  TTS_EQUAL((f2[ 1, 1, 1, 0, 0, 0 ]), 9);
  auto p          = v[ 0, 1, 1, 0, 1, 0 ]; // element 30
  kumi::get<2>(p) = 11;
  TTS_EQUAL((f2[ 0, 1, 1, 0, 1, 0 ]), 11);
  TTS_EQUAL(kumi::get<0>(v[ 0, 1, 1, 0, 1, 0 ]), 75.0); // untouched sibling leaf

  // Copy between 3-deep tiled interleaved regions of the same shape.
  auto dst = kwk::table(kwk::as<K>(), kwk::of_shape = shp, kwk::storage_order = kwk::aos_order);
  kwk::copy(dst, v);
  auto const r44 = dst[ 0, 0, 2, 1, 1, 0 ]; // element 44
  TTS_EQUAL(kumi::get<0>(r44), 110.0);
  TTS_EQUAL(kumi::get<1>(r44), 440);
  TTS_EQUAL(kumi::get<2>(r44), 2);
  TTS_EQUAL(kumi::get<3>(r44), 47);
};

TTS_CASE("Weird copy : coordinate-wise transpose between flat SoA (C domain) and AoS (Fortran "
         "domain)")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, double>; // R = 16

  // Same shape, opposite index domains : the flat-SoA source reads the C domain (strides [12, 6,
  // 2, 1]), each leaf a contiguous run over the whole domain ; the AoS destination reads the
  // Fortran domain (strides [1, 2, 4, 12]), the records contiguous. The copy is coordinate-wise
  // : out[c] = in[c], each side addressing c in its own domain.
  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {3_c, 2_c}
  };
  std::vector<K> src;
  for(int i = 0; i < 24; ++i) src.push_back(kumi::tuple {i, i * 0.5});

  auto soa = kwk::table(kwk::source = src, kwk::of_shape = shp);
  TTS_EQUAL(soa->topology().offset<0>(), 0u);
  TTS_EQUAL(soa->topology().offset<1>(), 96u); // 24 * sizeof(int)
  auto soaos = kwk::table(kwk::as<K>(), kwk::of_shape = shp, kwk::storage_order = kwk::aos_order);
  TTS_EQUAL(soaos->topology().offset<0>(), 0u);
  TTS_EQUAL(soaos->topology().offset<1>(), 8u);

  // flat SoA -> AoS : the destination coordinate holds the SOURCE's C-order element.
  kwk::copy(soaos, soa);
  for(int g0 = 0; g0 < 2; ++g0)
    for(int g1 = 0; g1 < 2; ++g1)
      for(int t0 = 0; t0 < 3; ++t0)
        for(int t1 = 0; t1 < 2; ++t1)
        {
          int const  e = g0 * 12 + g1 * 6 + t0 * 2 + t1; // flat C : the C-order element
          auto const r = soaos[ g0, g1, t0, t1 ];
          TTS_EQUAL(kumi::get<0>(r), e);
          TTS_EQUAL(kumi::get<1>(r), e * 0.5);
        }

  // AoS -> flat SoA : the destination coordinate holds the SOURCE's Fortran-order element.
  auto src_f =
      kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::aos_order);
  auto dst_c = kwk::table(kwk::as<K>(), kwk::of_shape = shp);
  kwk::copy(dst_c, src_f);
  for(int g0 = 0; g0 < 2; ++g0)
    for(int g1 = 0; g1 < 2; ++g1)
      for(int t0 = 0; t0 < 3; ++t0)
        for(int t1 = 0; t1 < 2; ++t1)
        {
          int const  e = g0 + 2 * g1 + 4 * t0 + 12 * t1; // Fortran : the record run paces it
          auto const r = dst_c[ g0, g1, t0, t1 ];
          TTS_EQUAL(kumi::get<0>(r), e);
          TTS_EQUAL(kumi::get<1>(r), e * 0.5);
        }
};

TTS_CASE("Weird copy : from a tile sub-view (tiled source) into a flat destination")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, double>;

  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {3_c, 2_c}
  };
  std::vector<K> src;
  for(int i = 0; i < 24; ++i) src.push_back(kumi::tuple {i, i * 0.5});

  // flat-SoA source : tile (1,0) holds C elements 12..17.
  auto v    = kwk::table(kwk::source = src, kwk::of_shape = shp);
  auto tile = v[ 1, 0 ];
  TTS_EQUAL(tile->size(), 6u);
  auto dst = kwk::table(kwk::as<K>(), kwk::shape {3_c, 2_c});
  kwk::copy(dst, tile);
  for(int t0 = 0; t0 < 3; ++t0)
    for(int t1 = 0; t1 < 2; ++t1)
    {
      int const  e = 12 + 2 * t0 + t1;
      auto const r = dst[ t0, t1 ];
      TTS_EQUAL(kumi::get<0>(r), e);
      TTS_EQUAL(kumi::get<1>(r), e * 0.5);
    }

  // AoS source : tile (1,1) starts at Fortran element 3, inner strides {4, 12}.
  auto v2 = kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::aos_order);
  auto tile2 = v2[ 1, 1 ];
  TTS_EQUAL(tile2->size(), 6u);
  auto dst2 = kwk::table(kwk::as<K>(), kwk::shape {3_c, 2_c}, kwk::storage_order = kwk::aos_order);
  kwk::copy(dst2, tile2);
  for(int t0 = 0; t0 < 3; ++t0)
    for(int t1 = 0; t1 < 2; ++t1)
    {
      int const  e = 3 + 4 * t0 + 12 * t1; // Fortran : the record run paces it
      auto const r = dst2[ t0, t1 ];
      TTS_EQUAL(kumi::get<0>(r), e);
      TTS_EQUAL(kumi::get<1>(r), e * 0.5);
    }
};

TTS_CASE("Weird record : runtime count recomputes the flat SoA block origins, AoS stays in-record")
{
  using namespace kwk::literals;
  using K          = kumi::tuple<double, int, char, int>;

  int const      n = 5; // runtime extent
  std::vector<K> src;
  for(int i = 0; i < n; ++i)
    src.push_back(kumi::tuple {i * 1.5, i * 100, static_cast<char>(i % 5), i + 7});

  // Flat SoA with runtime count : the leaf blocks are 5 scalars wide, padded to each leaf's
  // alignment : double[0..40) int[40..60) char[60..65) int[68..88).
  auto soa = kwk::table(
      kwk::allocator = kwk::heap, kwk::source = src, kwk::shape {static_cast<std::size_t>(n)});
  TTS_EQUAL(soa->size(), 5u);
  TTS_EQUAL(soa->topology().offset<0>(), 0u);
  TTS_EQUAL(soa->topology().offset<1>(), 40u);
  TTS_EQUAL(soa->topology().offset<2>(), 60u);
  TTS_EQUAL(soa->topology().offset<3>(), 68u);

  for(int i = 0; i < n; ++i)
  {
    auto const r = soa[ i ];
    TTS_EQUAL(kumi::get<0>(r), i * 1.5);
    TTS_EQUAL(kumi::get<1>(r), i * 100);
    TTS_EQUAL(kumi::get<2>(r), static_cast<char>(i % 5));
    TTS_EQUAL(kumi::get<3>(r), i + 7);
  }

  auto const* b = reinterpret_cast<unsigned char const*>(soa->storage().data());
  TTS_EQUAL(*reinterpret_cast<double const*>(b + 8), 1.5);
  TTS_EQUAL(*reinterpret_cast<int const*>(b + 68), 7);

  // Write-through on the runtime-count region.
  kwk::get<1>(soa)[ 2 ] = 999;
  TTS_EQUAL(kumi::get<1>(soa[ 2 ]), 999);

  // Flat AoS : the record layout is count-independent — the origins stay the in-record prefixes.
  auto aos = kwk::table(kwk::allocator = kwk::heap,
                        kwk::source    = src,
                        kwk::shape {static_cast<std::size_t>(n)},
                        kwk::storage_order = kwk::aos_order);
  TTS_EQUAL(aos->size(), 5u);
  TTS_EQUAL(aos->topology().offset<0>(), 0u);
  TTS_EQUAL(aos->topology().offset<1>(), 8u);
  TTS_EQUAL(aos->topology().offset<2>(), 12u);
  TTS_EQUAL(aos->topology().offset<3>(), 16u);
  TTS_EQUAL(kumi::get<0>(aos[ 4 ]), 6.0);
  TTS_EQUAL(kumi::get<2>(aos[ 4 ]), 4);
  TTS_EQUAL(kumi::get<3>(aos[ 4 ]), 11);
};
