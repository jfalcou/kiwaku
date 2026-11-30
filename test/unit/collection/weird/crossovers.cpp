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
#include "../../types.hpp"
#include <array>
#include <vector>

//==================================================================================================
// Weird crossovers : 3+-axis option combinations no single-feature case covers. Each case crosses
// kind x shape x order x boundary x base_index x traversal (or copy / quantizer / stride) so the
// per-leaf address rule, the halo pass-through and the origin shift are exercised together. Every
// expectation is an independent recomputation of the flat element index and the byte address.
//==================================================================================================

TTS_CASE("Crossover : padded record x AoS x extend halo — the ghost re-bases by the packed record")
{
  using namespace kwk::literals;
  using K = kumi::tuple<char, int>; // in-record : char@0 int@4, packed 5, record R = 8

  // 16 padded records (a 3-byte gap in each). The view anchors mid-buffer on record 10 (the
  // rank's local region [10, 14)), and extend<2> admits records 8, 9 and 14, 15 as ghosts.
  // Every fiber re-bases by the full record stride (8 bytes) — not the leaf size — so the char
  // ghost and the int ghost stay pinned to their in-record offsets (0 / 4) inside the neighbour
  // records.
  std::vector<K> recs;
  for(int r = 0; r < 16; ++r) recs.push_back(kumi::tuple {static_cast<char>(r), r * 100});

  auto v = kwk::view(kwk::source = &recs[ 10 ],
                     kwk::shape {4_c},
                     kwk::storage_order = kwk::aos_order,
                     kwk::extend<2>);
  TTS_EQUAL(v->size(), 4u);

  // Local records 10..13.
  TTS_EQUAL(kumi::get<0>(v[ 0 ]), char(10));
  TTS_EQUAL(kumi::get<1>(v[ 3 ]), 1300);

  // The ghosts read the neighbour records, leaf by leaf.
  TTS_EQUAL(kumi::get<0>(v[ -1 ]), char(9));
  TTS_EQUAL(kumi::get<1>(v[ -1 ]), 900);
  TTS_EQUAL(kumi::get<0>(v[ 4 ]), char(14));
  TTS_EQUAL(kumi::get<1>(v[ 4 ]), 1400);
  TTS_EQUAL(kumi::get<0>(v[ -2 ]), char(8));
  TTS_EQUAL(kumi::get<1>(v[ 5 ]), 1500);

  // Beyond the halo, the index clamps onto the nearest ghost edge.
  TTS_EQUAL(kumi::get<1>(v[ -3 ]), 800);
  TTS_EQUAL(kumi::get<1>(v[ 6 ]), 1500);

  // The field views carry the same record-paced ghost re-base.
  auto fc = kwk::get<0>(v);
  auto fi = kwk::get<1>(v);
  TTS_EQUAL((fc[ -2 ]), char(8));
  TTS_EQUAL((fi[ 5 ]), 1500);
};

TTS_CASE(
    "Crossover : fortran base_index x tiled grid — the 1-based origin shift rides the nested axes")
{
  using namespace kwk::literals;

  // 2x2 grid of 2x2 tiles : C flat e = g0*8 + g1*4 + t0*2 + t1. The fortran origin shifts every
  // logical axis by one, so t[i,j,t0,t1] (1-based) reads e of (i-1, j-1, t0-1, t1-1); the tile
  // sub-view keeps the same shift over its own flat tile shape.
  std::vector<int> src(16);
  for(std::size_t k = 0; k < src.size(); ++k) src[ k ] = static_cast<int>(k);

  auto t = kwk::table(kwk::source = src,
                      kwk::of_shape =
                          kwk::shape {
                              2_c, 2_c, kwk::shape {2_c, 2_c}
  },
                      kwk::fortran_index);
  TTS_EQUAL(t->size(), 16u);

  TTS_EQUAL((t[ 1, 1, 1, 1 ]), 0);
  TTS_EQUAL((t[ 2, 2, 2, 2 ]), 15);
  TTS_EQUAL((t[ 2, 1, 2, 1 ]), 10); // (1,0,1,0)
  TTS_EQUAL((t[ 1, 2, 2, 2 ]), 7);  // (0,1,1,1)
  TTS_EQUAL((t[ 1, 1, 2, 2 ]), 3);  // (0,0,1,1)
  TTS_EQUAL((t[ 2, 1, 1, 2 ]), 9);  // (1,0,0,1)

  // A borrowed view over the table re-derives the same 1-based pipeline over the nested shape.
  auto v = kwk::view(kwk::source = t);
  TTS_EQUAL((v[ 1, 1, 1, 1 ]), 0);
  TTS_EQUAL((v[ 2, 2, 2, 2 ]), 15);
  TTS_EQUAL((v[ 2, 1, 2, 1 ]), 10);

  // Partial indexing consumes the LOGICAL leading coordinates : t[2,2] anchors on the physical
  // (1,1) tile — record 12 — and the tile sub-view keeps the 1-based pipeline over its own
  // shape {2,2} (strides {2,1}).
  auto tile = t[ 2, 2 ];
  TTS_EQUAL((tile[ 1, 1 ]), 12);
  TTS_EQUAL((tile[ 1, 2 ]), 13);
  TTS_EQUAL((tile[ 2, 1 ]), 14);
  TTS_EQUAL((tile[ 2, 2 ]), 15);
  // The write path re-anchors through the same shift.
  tile[ 2, 2 ] = 99;
  TTS_EQUAL((t[ 2, 2, 2, 2 ]), 99);
  // The 1-based anchor of the first tile is the origin record itself.
  auto tile0 = t[ 1, 1 ];
  TTS_EQUAL((tile0[ 2, 2 ]), 3);
};

TTS_CASE("Crossover : unbalanced nested kind x interleaved (AoS) tiled x tile slice")
{
  using namespace kwk::literals;
  // Unbalanced : leaf a at depth 1, leaves b/c at depth 2 — the nested readout's gate is false,
  // so the interleaved tiled space reads the flat leaves through the in-record walk (a@0, b@4,
  // c@8, R = 12), Fortran-paced per record.
  using K  = kumi::tuple<int, kumi::tuple<int, int>>;

  auto shp = kwk::shape {
      2_c, kwk::shape {2_c, 2_c}
  };
  std::vector<K> src;
  for(int i = 0; i < 8; ++i)
    src.push_back(kumi::tuple {
        100 + i, kumi::tuple {200 + i, 300 + i}
    });

  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::aos_order);
  TTS_EQUAL(v->size(), 8u);

  // Full-coordinate reads : the interleaved (AoS) tiled space paces its elements Fortran-wise,
  // e = g + 2*t0 + 4*t1 (the grid axis is the fast one).
  TTS_EQUAL(kumi::get<0>(v[ 0, 0, 0 ]), 100);
  TTS_EQUAL(kumi::get<0>(kumi::get<1>(v[ 0, 0, 0 ])), 200);
  TTS_EQUAL(kumi::get<1>(kumi::get<1>(v[ 1, 1, 1 ])), 307);
  TTS_EQUAL(kumi::get<0>(kumi::get<1>(v[ 1, 1, 1 ])), 207);

  // Physical : record e at byte 12e, leaves at the in-record offsets.
  auto const* b = reinterpret_cast<unsigned char const*>(v->storage().data());
  TTS_EQUAL(*reinterpret_cast<int const*>(b + 12 * 7), 107);
  TTS_EQUAL(*reinterpret_cast<int const*>(b + 12 * 7 + 4), 207);
  TTS_EQUAL(*reinterpret_cast<int const*>(b + 12 * 7 + 8), 307);

  // The tile slice v[1] re-anchors to element 1 (the grid axis is the fast one) and reads its
  // own 4 records.
  auto tile = v[ 1 ];
  TTS_EQUAL(tile->size(), 4u);
  TTS_EQUAL(kumi::get<0>(tile[ 0, 0 ]), 101);
  TTS_EQUAL(kumi::get<1>(kumi::get<1>(tile[ 1, 1 ])), 307);

  // Field views of the interleaved tiled space pace the record on every axis.
  TTS_EQUAL((kwk::get<0>(v)[ 1, 1, 0 ]), 103);
  TTS_EQUAL((kwk::get<1>(v)[ 0, 0, 1 ]), 204);
  TTS_EQUAL((kwk::get<2>(v)[ 1, 0, 1 ]), 305);
};

TTS_CASE("Crossover : grid-range slicer over a tiled shape — the nested axis passes as one group")
{
  using namespace kwk::literals;

  // 2x2 grid of 2x2 tiles : C flat e = g0*8 + g1*4 + t0*2 + t1. One slicer per TOP-LEVEL mode :
  // a concrete range on the flat grid axes, the wildcard on the nested one — the nested axis is
  // selected as ONE block (whole-group pass-through), its extent and strides ride through.
  std::vector<int> src(16);
  for(std::size_t k = 0; k < src.size(); ++k) src[ k ] = static_cast<int>(k);

  auto t = kwk::table(kwk::source   = src,
                      kwk::of_shape = kwk::shape {
                          2_c, 2_c, kwk::shape {2_c, 2_c}
  });
  TTS_EQUAL(t->size(), 16u);

  // The whole-group spelling over the nested axis : the wildcard (a bare `kwk::_` is ambiguous
  // between the scalar-index and slicer overloads, so it is spelled as an explicit slicer).
  auto const WG = kwk::slicer {kwk::_, kwk::_, kwk::_};

  // The identity view keeps the nested group whole.
  auto       w  = t[ WG, WG, WG ];
  TTS_EQUAL(w->size(), 16u);
  TTS_EQUAL((w[ 1, 0, 1, 0 ]), 10);

  // A grid-range slice : the first grid row only — the nested group rides along whole.
  auto row = t[ kwk::first(1), WG, WG ];
  TTS_EQUAL(row->size(), 8u);
  TTS_EQUAL((row[ 0, 0, 0, 0 ]), 0);
  TTS_EQUAL((row[ 0, 1, 0, 0 ]), 4);
  TTS_EQUAL((row[ 0, 1, 1, 1 ]), 7);
  // The write path aliases the parent through the sliced tile.
  row[ 0, 1, 1, 1 ] = 99;
  TTS_EQUAL((t[ 0, 1, 1, 1 ]), 99);

  // A mid-grid range : row [1, 2) — the origin anchors on g0 = 1.
  auto r1 = t[ kwk::between(1, 2), WG, WG ];
  TTS_EQUAL(r1->size(), 8u);
  TTS_EQUAL((r1[ 0, 0, 0, 0 ]), 8);
  TTS_EQUAL((r1[ 0, 1, 1, 1 ]), 15);

  // The nested group cannot be partially selected : any non-whole-group spelling over the
  // nested axis (e.g. kwk::first(1) or kwk::between(0, 1) on the third index) is a
  // compile-time rejection at the extent gate — the slicing path is noexcept, so the refusal
  // is a static_assert, not a catchable error. The gate is a HARD error (a custom message at
  // the user's call site), not a SFINAE-soft constraint, so it cannot be pinned by
  // TTS_EXPECT_NOT_COMPILES (which only sees rejections that stay soft in a requires context).
};

TTS_CASE("Crossover : labeled record x nested tiled x field view of a tile — names survive the cut")
{
  using namespace kwk::literals;
  using V  = kumi::tuple<float, double>;
  using K  = kumi::record<kumi::field<kumi::name<"vec">, V>, kumi::field<kumi::name<"tag">, int>>;

  // 2x2 grid of 2x2 tiles, 16 records, C element e = g0*8 + g1*4 + t0*2 + t1.
  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  std::vector<K> src;
  for(int i = 0; i < 16; ++i)
    src.push_back(kumi::make_record(
        kumi::field<kumi::name<"vec">, V> {
            kumi::tuple {0.25f * static_cast<float>(i), i * 1.5}
    },
        kumi::field<kumi::name<"tag">, int> {i * 7}));
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp);
  TTS_EQUAL(v->size(), 16u);

  // Named access through the full proxy at a mid-grid position (e = 10).
  auto rec = v[ 1, 0, 1, 0 ];
  TTS_EQUAL(kumi::get<kumi::name<"tag"> {}>(rec), 70);
  TTS_EQUAL(kumi::get<1>(kumi::get<kumi::name<"vec"> {}>(rec)), 15.0);

  // The tile sub-view keeps the labeled proxy : tile (1,1) starts at e = 12, so tile[1,0] is e 14.
  auto tile = v[ 1, 1 ];
  TTS_EQUAL(tile->size(), 4u);
  auto trec = tile[ 1, 0 ];
  TTS_EQUAL(kumi::get<kumi::name<"tag"> {}>(trec), 98);
  TTS_EQUAL(kumi::get<0>(kumi::get<kumi::name<"vec"> {}>(trec)), 3.5f);

  // A field view OF the tile (leaf 1 : the double of "vec") paces the tile's own axes.
  auto ft = kwk::get<1>(tile);
  TTS_EQUAL(ft->kind(), (kwk::as<double>()));
  TTS_EQUAL((ft[ 1, 0 ]), 14 * 1.5);
  TTS_EQUAL((ft[ 0, 1 ]), 13 * 1.5);

  // Write through the named proxy of the tile aliases the parent record.
  kumi::get<kumi::name<"tag"> {}>(tile[ 0, 1 ]) = -7;
  TTS_EQUAL(kumi::get<kumi::name<"tag"> {}>(v[ 1, 1, 0, 1 ]), -7);
};

TTS_CASE_TPL("Crossover : 0-sized tiled product x every storage order", kwk::test::product_orders)
<typename O>(tts::type<O>)
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, double>;
  auto shp = kwk::shape {
      0_c, kwk::shape {2_c, 2_c}
  };

  // A zero grid extent under a nested tile : the region is empty, but the kind and the nested
  // shape must survive the construction under this order.
  auto t = kwk::table(kwk::as<K>(), kwk::of_shape = shp, kwk::storage_order = O {});
  TTS_EQUAL(t->size(), 0u, REQUIRED);
  TTS_EQUAL(t->kind(), (kwk::as<K>()));

  // The flat 0-sized spelling as well.
  auto f = kwk::table(kwk::as<K>(), kwk::shape {0_c}, kwk::storage_order = O {});
  TTS_EQUAL(f->size(), 0u, REQUIRED);
  TTS_EQUAL(f->kind(), (kwk::as<K>()));
};

TTS_CASE(
    "Crossover : quantizer x extend halo x product — the snap precedes the record pass-through")
{
  using namespace kwk::literals;
  using K            = kumi::tuple<float, int>;

  // 6 records, the view anchors mid-buffer on record 2 (the local region [2, 4)) and extend<1>
  // ghosts. The continuous gate snaps the real tap first, then the halo rule passes the integer
  // index through to the neighbour record (leaf-by-leaf, like the rank ghost).
  std::vector<K> src = {
      kumi::tuple { 0.f,   0},
      kumi::tuple {1.5f, 100},
      kumi::tuple { 3.f, 200},
      kumi::tuple {4.5f, 300},
      kumi::tuple { 6.f, 400},
      kumi::tuple {7.5f, 500}
  };

  auto v = kwk::view(kwk::source = &src[ 2 ],
                     kwk::shape {2_c},
                     kwk::storage_order = kwk::aos_order,
                     kwk::extend<1>,
                     kwk::continuous = kwk::floor);

  TTS_EQUAL(kumi::get<0>(v[ 0.0 ]), 3.f); // record 2
  TTS_EQUAL(kumi::get<1>(v[ 0.0 ]), 200);
  TTS_EQUAL(kumi::get<0>(v[ -0.3 ]), 1.5f); // floor(-0.3) = -1 -> left ghost, record 1
  TTS_EQUAL(kumi::get<1>(v[ -0.3 ]), 100);
  TTS_EQUAL(kumi::get<0>(v[ -1.7 ]), 1.5f); // floor(-1.7) = -2 -> clamps onto ghost edge -1
  TTS_EQUAL(kumi::get<1>(v[ 1.9 ]), 300);   // floor(1.9) = 1 -> record 3
  TTS_EQUAL(kumi::get<0>(v[ 2.2 ]), 6.f);   // floor(2.2) = 2 -> right ghost, record 4
  TTS_EQUAL(kumi::get<1>(v[ 3.4 ]), 400);   // floor(3.4) = 3 -> clamps onto the ghost edge 2
};

TTS_CASE(
    "Crossover : kwk::copy across nested shapes with an order change (SoA-tiled -> interleaved)")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, double>;

  // The source is a 2x(2x2) grid in the default SoA-tiled order (C element e = g*4 + t0*2 + t1);
  // the destination is the same nested shape in the interleaved (AoS) order. The copy must
  // transpose the blocked SoA fibers into record-interleaved memory, coordinate-wise.
  auto shp = kwk::shape {
      2_c, kwk::shape {2_c, 2_c}
  };
  std::vector<K> src;
  for(int i = 0; i < 8; ++i) src.push_back(kumi::tuple {i, i * 0.5});

  auto s   = kwk::table(kwk::source = src, kwk::of_shape = shp);
  auto dst = kwk::table(kwk::as<K>(), kwk::of_shape = shp, kwk::storage_order = kwk::aos_order);
  kwk::copy(dst, s);

  TTS_EQUAL(kumi::get<0>(dst[ 0, 0, 0 ]), 0);
  TTS_EQUAL(kumi::get<1>(dst[ 0, 0, 0 ]), 0.0);
  TTS_EQUAL(kumi::get<0>(dst[ 1, 0, 1 ]), 5);
  TTS_EQUAL(kumi::get<1>(dst[ 1, 0, 1 ]), 2.5); // crosses the source's tile boundary
  TTS_EQUAL(kumi::get<0>(dst[ 1, 1, 1 ]), 7);
  TTS_EQUAL(kumi::get<1>(dst[ 1, 1, 1 ]), 3.5);
};

TTS_CASE("Crossover : morton traversal x fortran origin x wrap boundary")
{
  using namespace kwk::literals;

  // 2x2 Z-order over the buffer {1,2,3,4} : (0,0)->1, (0,1)->2, (1,0)->3, (1,1)->4. The fortran
  // origin shifts the logical tap before the curve, the wrap folds the out-of-range axis modulo
  // 2 before the origin shift is undone — the three adapters compose in the chain.
  float ref[ 4 ] = {1.f, 2.f, 3.f, 4.f};
  auto  t        = kwk::table(kwk::source = ref,
                              kwk::shape {2_c, 2_c},
                              kwk::traversal = kwk::morton,
                              kwk::fortran_index,
                              kwk::wrap);

  TTS_EQUAL((t[ 1, 1 ]), 1.f); // (0,0)
  TTS_EQUAL((t[ 2, 1 ]), 3.f); // (1,0)
  TTS_EQUAL((t[ 1, 2 ]), 2.f); // (0,1)
  TTS_EQUAL((t[ 2, 2 ]), 4.f); // (1,1)

  // The pipeline composes base -> wrap -> curve : the base shift runs first, then the
  // wrap folds the out-of-range axis modulo the extent, and only then the curve maps the tap.
  TTS_EQUAL((t[ 0, 1 ]), 3.f); // (-1,0) -> (1,0)
  TTS_EQUAL((t[ 1, 0 ]), 2.f); // (0,-1) -> (0,1)
  TTS_EQUAL((t[ 0, 0 ]), 4.f); // (-1,-1) -> (1,1)
  TTS_EQUAL((t[ 3, 3 ]), 1.f); // (2,2) -> (0,0)
};

TTS_CASE("Crossover : explicit non-canonical stride x product kind")
{
  using namespace kwk::literals;
  using K                = kumi::tuple<int, double>;

  // A 2x2 record table under the bijective non-canonical stride (1, 2) : slot(i,j) = i*1 + j*2.
  // The embedding permutes the slots, not the readout — the fill scatters the source's walk to
  // the strided slots, so t(i, j) holds the (i*2 + j)-th source record. The per-leaf fibers
  // inherit the strided addressing.
  float          fs[ 4 ] = {1.f, 2.f, 3.f, 4.f};
  std::vector<K> src;
  for(int i = 0; i < 4; ++i) src.push_back(kumi::tuple {i + 1, fs[ i ]});

  auto t =
      kwk::table(kwk::source = src, kwk::shape {2_c, 2_c}, kwk::of_stride = kwk::stride {1_c, 2_c});
  TTS_EQUAL(t->stride(), (kwk::stride {1_c, 2_c}));

  TTS_EQUAL(kumi::get<0>(t[ 0, 0 ]), 1);
  TTS_EQUAL(kumi::get<0>(t[ 1, 0 ]), 3);
  TTS_EQUAL(kumi::get<0>(t[ 0, 1 ]), 2);
  TTS_EQUAL(kumi::get<0>(t[ 1, 1 ]), 4);

  // Field views keep the strided walk.
  auto f0 = kwk::get<0>(t);
  auto f1 = kwk::get<1>(t);
  TTS_EQUAL((f0[ 1, 0 ]), 3);
  TTS_EQUAL((f1[ 0, 1 ]), 2.f);
  TTS_EQUAL((f1[ 1, 1 ]), 4.f);
};

TTS_CASE("Crossover : const source x product x clamp x field view — every write path stays closed")
{
  using namespace kwk::literals;
  using K                     = kumi::tuple<float, double>;

  std::array<K, 4> const cref = {
      kumi::tuple {0.f, 0.},
       kumi::tuple {1.f, 2.},
       kumi::tuple {2.f, 4.},
       kumi::tuple {3.f, 6.}
  };

  auto v = kwk::view(
      kwk::source = cref, kwk::shape {4_c}, kwk::storage_order = kwk::aos_order, kwk::clamp);
  TTS_EQUAL(v->size(), 4u);

  // The clamp passes the out-of-range tap onto the last record, through the proxy...
  TTS_EQUAL(kumi::get<0>(v[ 5 ]), 3.f);
  TTS_EQUAL(kumi::get<1>(v[ 9 ]), 6.);

  // ...and the write stays closed at every level : the proxy, the field view, the sliced proxy.
  TTS_EXPECT_NOT_COMPILES(v, { kumi::get<0>(v[ 0 ]) = 9.f; });

  auto f = kwk::get<0>(v);
  TTS_EQUAL((f[ 3 ]), 3.f);
  TTS_EXPECT_NOT_COMPILES(f, { f[ 3 ] = 9.f; });

  auto s = v[ kwk::slicer {1_c, 3_c, 1_c} ];
  TTS_EQUAL(kumi::get<1>(s[ 1 ]), 4.);
  TTS_EXPECT_NOT_COMPILES(s, { kumi::get<1>(s[ 0 ]) = 9.; });
};

TTS_CASE("Crossover : runtime inner extent x nested product x heap — the group sizes at runtime")
{
  using namespace kwk::literals;
  using K          = kumi::tuple<int, long>;

  // The inner group's first extent is a runtime value : the nested (2, {n, 2}) shape owns its
  // region on the heap and the per-leaf readout paces the runtime-sized inner block.
  int            n = 3;
  std::vector<K> src;
  for(int i = 0; i < 12; ++i) src.push_back(kumi::tuple {i, i * 10L});

  auto t = kwk::table(kwk::allocator = kwk::heap,
                      kwk::source    = src,
                      kwk::shape {
                          2_c, kwk::shape {n, 2_c}
  });
  TTS_EQUAL(t->size(), 12u, REQUIRED);

  // C element e = g*6 + m*2 + k.
  TTS_EQUAL(kumi::get<0>(t[ 1, 2, 0 ]), 10);
  TTS_EQUAL(kumi::get<1>(t[ 1, 2, 0 ]), 100L);
  TTS_EQUAL(kumi::get<0>(t[ 0, 1, 1 ]), 3);

  // Field views pace the runtime inner block.
  TTS_EQUAL((kwk::get<0>(t)[ 0, 1, 1 ]), 3);
  TTS_EQUAL((kwk::get<1>(t)[ 1, 0, 0 ]), 60L);

  // The tile slice t[1] re-anchors to element 6.
  auto tile = t[ 1 ];
  TTS_EQUAL(tile->size(), 6u);
  TTS_EQUAL(kumi::get<0>(tile[ 1, 0 ]), 8);
};

TTS_CASE("Crossover : extend halo x 2-D extent x fortran — the ghost reads per axis, 1-based")
{
  using namespace kwk::literals;

  // A 2x4 local rank in a 4x6 buffer (row width 6), halo 1 on both axes, 1-based origin : the
  // logical (i, j) 1-based reads buffer (i, j) = i*10 + j, the ghosts read the neighbour rows /
  // columns, and the beyond-halo taps clamp per axis.
  float global[ 24 ] = {};
  for(int r = 0; r < 4; ++r)
    for(int c = 0; c < 6; ++c) global[ 6 * r + c ] = static_cast<float>(10 * r + c);

  auto v = kwk::view(kwk::source = &global[ 7 ],
                     kwk::shape {2_c, 4_c},
                     kwk::of_stride = kwk::stride {6_c, 1_c},
                     kwk::fortran_index,
                     kwk::extend<1>);

  // The local 2x4 block : logical (i,j) -> buffer (i, j).
  TTS_EQUAL((v[ 1, 1 ]), 11.f);
  TTS_EQUAL((v[ 2, 4 ]), 24.f);

  // The edge halos read the four neighbours.
  TTS_EQUAL((v[ 0, 1 ]), 1.f);  // top row, col 1
  TTS_EQUAL((v[ 3, 1 ]), 31.f); // bottom row
  TTS_EQUAL((v[ 1, 0 ]), 10.f); // left column
  TTS_EQUAL((v[ 1, 5 ]), 15.f); // right column

  // The corner halos read the diagonals.
  TTS_EQUAL((v[ 0, 0 ]), 0.f);
  TTS_EQUAL((v[ 0, 5 ]), 5.f);
  TTS_EQUAL((v[ 3, 5 ]), 35.f);

  // Beyond the halo, each axis clamps onto its own halo edge.
  TTS_EQUAL((v[ -1, 1 ]), 1.f);
  TTS_EQUAL((v[ 3, 6 ]), 35.f);
};
