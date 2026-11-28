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
#include <kumi/product_types/record.hpp>
#include <vector>

//==================================================================================================
// Labeled record kinds (record-proxy) : a `kumi::record` with named fields flattens to the same
// SoA leaves, and the element proxy mirrors the labeled nesting — a record of references that
// unpacks by name and writes through to the blob. Covered over flat, nested and 3-deep nested
// shapes.
//==================================================================================================
TTS_CASE("Record kind : nested record field names via a labeled record wrapper")
{
  using namespace kwk::literals;
  using K            = kumi::record<kumi::field<kumi::name<"v">, kumi::tuple<float, double>>,
                                    kumi::field<kumi::name<"u">, int>>;

  // Build via make_record : a labeled record wrapping a nested tuple + an int.
  using V            = kumi::tuple<float, double>;
  std::vector<K> aos = {
      kumi::make_record(kumi::field<kumi::name<"v">, V> {kumi::tuple {1.f, 10.}},
                        kumi::field<kumi::name<"u">, int> {                   100}
        ),
      kumi::make_record(kumi::field<kumi::name<"v">, V> {kumi::tuple {2.f, 20.}},
                        kumi::field<kumi::name<"u">, int> {                   200}
        )
  };

  auto v = kwk::table(kwk::source = aos, kwk::as<K>());
  TTS_EQUAL(v->size(), 2);

  auto fx = kwk::get<0>(v);
  auto fy = kwk::get<1>(v);
  auto fi = kwk::get<2>(v);
  TTS_EQUAL(fx[ 0 ], 1.f);
  TTS_EQUAL(fy[ 1 ], 20.);
  TTS_EQUAL(fi[ 1 ], 200);

  // Proxy is a labeled record of references : access by name and unpack.
  auto rec = v[ 0 ];
  TTS_EQUAL(kumi::get<kumi::name<"u"> {}>(rec), 100);
  TTS_EQUAL(kumi::get<0>(kumi::get<kumi::name<"v"> {}>(rec)), 1.f);
};

TTS_CASE("Record kind : labeled record containing a tuple, over a nested shape (flat SoA)")
{
  using namespace kwk::literals;
  using V  = kumi::tuple<float, double>;
  using K  = kumi::record<kumi::field<kumi::name<"vec">, V>, kumi::field<kumi::name<"tag">, int>>;
  // flattened leaves : float@0 double@8 int@16 (record footprint R = 24)

  // A 2x3 grid of 2x2 tiles : flat axes [g0, g1, t0, t1] of extents [2, 3, 2, 2], 24 records. The
  // record axis is spliced FIRST (SoA), so the reading is the flat SoA over the WHOLE domain :
  // 24 elements per leaf, leaf 1 after 24·4 = 96 (aligned), leaf 2 after 96 + 24·8 = 288.
  auto shp = kwk::shape {
      2_c, 3_c, kwk::shape {2_c, 2_c}
  };
  std::vector<K> src;
  for(int i = 0; i < 24; ++i)
    src.push_back(kumi::make_record(
        kumi::field<kumi::name<"vec">, V> {
            kumi::tuple {0.25f * static_cast<float>(i), i * 1.5}
    },
        kumi::field<kumi::name<"tag">, int> {i * 7}));
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp);
  TTS_EQUAL(v->size(), 24u);
  TTS_EQUAL(v->kind(), (kwk::as<K>()));
  TTS_EQUAL(v->topology().offset<0>(), 0u);
  TTS_EQUAL(v->topology().offset<1>(), 96u);
  TTS_EQUAL(v->topology().offset<2>(), 288u);

  // Full-coordinate reads through the named-field proxy : e = g0*12 + g1*4 + t0*2 + t1.
  for(int g0 = 0; g0 < 2; ++g0)
    for(int g1 = 0; g1 < 3; ++g1)
      for(int t0 = 0; t0 < 2; ++t0)
        for(int t1 = 0; t1 < 2; ++t1)
        {
          int const  e  = g0 * 12 + g1 * 4 + t0 * 2 + t1;
          auto const r  = v[ g0, g1, t0, t1 ];
          auto const vv = kumi::get<kumi::name<"vec"> {}>(r);
          TTS_EQUAL(kumi::get<0>(vv), 0.25f * static_cast<float>(e));
          TTS_EQUAL(kumi::get<1>(vv), e * 1.5);
          TTS_EQUAL(kumi::get<kumi::name<"tag"> {}>(r), e * 7);
        }

  // The proxy mirrors the labeled nesting : a record of (tuple of references, reference).
  auto rec = v[ 1, 2, 1, 0 ]; // element 22
  TTS_TYPE_IS(std::remove_cvref_t<decltype(rec)>,
              (kumi::record<kumi::field<kumi::name<"vec">, kumi::tuple<float&, double&>>,
                            kumi::field<kumi::name<"tag">, int&>>));
  auto rvec = kumi::get<kumi::name<"vec"> {}>(rec);
  TTS_EQUAL(kumi::get<0>(rvec), 5.5f);
  TTS_EQUAL(kumi::get<1>(rvec), 33.0);
  TTS_EQUAL(kumi::get<kumi::name<"tag"> {}>(rec), 154);

  // Field views index the flattened leaf space (vec.x, vec.y, tag).
  auto f0 = kwk::get<0>(v);
  auto f1 = kwk::get<1>(v);
  auto f2 = kwk::get<2>(v);
  TTS_EQUAL(f0->kind(), (kwk::as<float>()));
  TTS_EQUAL(f1->kind(), (kwk::as<double>()));
  TTS_EQUAL(f2->kind(), (kwk::as<int>()));
  TTS_EQUAL((f0[ 1, 2, 1, 0 ]), 5.5f);
  TTS_EQUAL((f1[ 0, 2, 0, 1 ]), 13.5);
  TTS_EQUAL((f2[ 1, 1, 1, 1 ]), 133);

  // Sliced field views down to a tile pace by the leaf size.
  auto f1v = f1[ 1, 2 ]; // elements 20..23
  TTS_EQUAL(f1v->size(), 4u);
  for(int t0 = 0; t0 < 2; ++t0)
    for(int t1 = 0; t1 < 2; ++t1) TTS_EQUAL((f1v[ t0, t1 ]), (20 + 2 * t0 + t1) * 1.5);
  auto f0v = f0[ 0, 1 ]; // elements 4..7
  TTS_EQUAL((f0v[ 1, 1 ]), 1.75f);

  // Field view of a tile sub-view : flat again, paced by the leaf size.
  auto tile = v[ 1, 2 ];
  auto ft   = kwk::get<1>(tile);
  TTS_EQUAL((ft[ 1, 1 ]), 34.5);

  // Write through the named-field proxy; visible through the leaf view.
  auto r14                             = v[ 1, 0, 1, 0 ]; // element 14
  kumi::get<kumi::name<"tag"> {}>(r14) = -9;
  TTS_EQUAL((f2[ 1, 0, 1, 0 ]), -9);
  TTS_EQUAL(kumi::get<0>(kumi::get<kumi::name<"vec"> {}>(r14)), 3.5f); // sibling untouched

  // Copy into a fresh region of the same nested shape.
  auto dst = kwk::table(kwk::as<K>(), kwk::of_shape = shp);
  kwk::copy(dst, v);
  auto const rc  = dst[ 0, 2, 1, 1 ]; // element 11
  auto const rcv = kumi::get<kumi::name<"vec"> {}>(rc);
  TTS_EQUAL(kumi::get<0>(rcv), 2.75f);
  TTS_EQUAL(kumi::get<1>(rcv), 16.5);
  TTS_EQUAL(kumi::get<kumi::name<"tag"> {}>(rc), 77);
};

TTS_CASE("Record kind : labeled record containing a tuple, over a 3-deep nested shape (nested "
         "readout)")
{
  using namespace kwk::literals;
  using V  = kumi::tuple<float, double>;
  using K  = kumi::record<kumi::field<kumi::name<"vec">, V>, kumi::field<kumi::name<"tag">, int>>;
  // leaves float@0 double@8 int@16 ; the NESTED readout : the record's top-level elements (vec,
  // tag) pace the shape's block hierarchy (16, then 4) — vec.x @ 0, vec.y @ 16 (after 4 floats in
  // the first sub-block), tag @ 192 (after the 16-element vec run : 4 sub-blocks · 48).

  // 3-deep : 2x3 grid of 2x2 grids of 2x2 tiles. Flat axes [g0, g1, a0, a1, b0, b1] of
  // extents [2, 3, 2, 2, 2, 2] (C order), 96 records.
  auto shp = kwk::shape {
      2_c, 3_c, kwk::shape {2_c, 2_c, kwk::shape {2_c, 2_c}}
  };
  std::vector<K> src;
  for(int i = 0; i < 96; ++i)
    src.push_back(kumi::make_record(
        kumi::field<kumi::name<"vec">, V> {
            kumi::tuple {0.5f * static_cast<float>(i), i * 2.0}
    },
        kumi::field<kumi::name<"tag">, int> {i * 3}));
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp);
  TTS_EQUAL(v->size(), 96u);
  TTS_EQUAL(v->topology().offset<0>(), 0u);
  TTS_EQUAL(v->topology().offset<1>(), 16u);
  TTS_EQUAL(v->topology().offset<2>(), 192u);

  // Full-coordinate reads : e = g0*48 + g1*16 + a0*8 + a1*4 + b0*2 + b1.
  for(int g0 = 0; g0 < 2; ++g0)
    for(int g1 = 0; g1 < 3; ++g1)
      for(int a0 = 0; a0 < 2; ++a0)
        for(int a1 = 0; a1 < 2; ++a1)
          for(int b0 = 0; b0 < 2; ++b0)
            for(int b1 = 0; b1 < 2; ++b1)
            {
              int const  e  = g0 * 48 + g1 * 16 + a0 * 8 + a1 * 4 + b0 * 2 + b1;
              auto const r  = v[ g0, g1, a0, a1, b0, b1 ];
              auto const vv = kumi::get<kumi::name<"vec"> {}>(r);
              TTS_EQUAL(kumi::get<0>(vv), 0.5f * static_cast<float>(e));
              TTS_EQUAL(kumi::get<1>(vv), e * 2.0);
              TTS_EQUAL(kumi::get<kumi::name<"tag"> {}>(r), e * 3);
            }

  // Deep tile sub-view : v[1,2] starts at element 80, inner shape {2, 2, {2, 2}}.
  auto tile = v[ 1, 2 ];
  TTS_EQUAL(tile->size(), 16u);
  auto const r80 = tile[ 0, 0, 0, 0 ];
  TTS_EQUAL(kumi::get<1>(kumi::get<kumi::name<"vec"> {}>(r80)), 160.0);
  TTS_EQUAL(kumi::get<kumi::name<"tag"> {}>(r80), 240);
  auto const r95 = tile[ 1, 1, 1, 1 ];
  TTS_EQUAL(kumi::get<0>(kumi::get<kumi::name<"vec"> {}>(r95)), 47.5f);
  TTS_EQUAL(kumi::get<kumi::name<"tag"> {}>(r95), 285);

  // Field views over the 3-deep nested readout ; slicing keeps the nested pacing while a slice
  // down to the innermost tile paces by the leaf size.
  auto f2 = kwk::get<2>(v);
  TTS_EQUAL(f2->kind(), (kwk::as<int>()));
  TTS_EQUAL((f2[ 1, 2, 0, 0, 0, 0 ]), 240);
  TTS_EQUAL((f2[ 0, 1, 1, 1, 1, 1 ]), 93);
  auto f2b = f2[ 1, 2 ]; // still nested : inner {2, 2, {2, 2}}
  TTS_EQUAL((f2b[ 1, 0, 1, 1 ]), 273);
  auto f2t = f2[ 1, 2, 1, 1 ]; // flat tile {2, 2} : elements 92..95
  TTS_EQUAL(f2t->size(), 4u);
  for(int b0 = 0; b0 < 2; ++b0)
    for(int b1 = 0; b1 < 2; ++b1) TTS_EQUAL((f2t[ b0, b1 ]), (92 + 2 * b0 + b1) * 3);

  // Write through the deep tile sub-view's proxy; aliases the parent's leaf view.
  kumi::get<kumi::name<"tag"> {}>(tile[ 0, 0, 0, 0 ]) = -5;
  TTS_EQUAL((f2[ 1, 2, 0, 0, 0, 0 ]), -5);
};
