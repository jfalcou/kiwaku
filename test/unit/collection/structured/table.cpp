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
#include <array>
#include <vector>
#include <utility>

TTS_CASE("Build a product-kind (SoA) table from a struct-of-pointers source")
{
  using namespace kwk::literals;
  using K                  = kumi::tuple<float, double>;

  std::array<float, 4>  xs = {1.f, 2.f, 3.f, 4.f};
  std::array<double, 4> ys = {10., 20., 30., 40.};

  auto                  v =
      kwk::table(kwk::source = kumi::tuple {xs.data(), ys.data()}, kwk::shape {4_c}, kwk::as<K>());

  TTS_EQUAL(v.ndim, 1);
  TTS_EQUAL(v->size(), 4);
  TTS_EQUAL(v->kind(), (kwk::as<K>()));

  // A product kind is an owning table: the fresh region is at least as large as the sum of the two
  // SoA fibers (4 floats + 4 doubles), and the object no longer aliases the source arrays.
  TTS_EQUAL(sizeof(v) >= (4 * sizeof(float) + 4 * sizeof(double)), true);

  // Per-field views over the SoA fibers.
  auto fx = kwk::get<0>(v);
  auto fy = kwk::get<1>(v);
  TTS_EQUAL(fx->kind(), (kwk::as<float>()));
  TTS_EQUAL(fy->kind(), (kwk::as<double>()));

  for(int k = 0; k < 4; ++k)
  {
    TTS_EQUAL(fx[ k ], xs[ static_cast<std::size_t>(k) ]);
    TTS_EQUAL(fy[ k ], ys[ static_cast<std::size_t>(k) ]);
    TTS_EQUAL(kwk::get<0>(v)[ k ], xs[ static_cast<std::size_t>(k) ]);
  }
};

TTS_CASE("Product-kind field views alias the parent storage")
{
  using namespace kwk::literals;
  using K                  = kumi::tuple<float, double>;

  std::array<float, 4>  xs = {1.f, 2.f, 3.f, 4.f};
  std::array<double, 4> ys = {10., 20., 30., 40.};

  auto                  v =
      kwk::table(kwk::source = kumi::tuple {xs.data(), ys.data()}, kwk::shape {4_c}, kwk::as<K>());

  // Writing through a field view is visible through the parent's other field view.
  kwk::get<0>(v)[ 1 ] = 111.f;
  kwk::get<1>(v)[ 2 ] = 222.;
  TTS_EQUAL(kwk::get<0>(v)[ 1 ], 111.f);
  TTS_EQUAL(kwk::get<1>(v)[ 2 ], 222.);
  TTS_EQUAL(kwk::get<0>(v)[ 0 ], 1.f);
  TTS_EQUAL(kwk::get<0>(v)[ 3 ], 4.f);
};

TTS_CASE("Build a 2D product-kind (SoA) table")
{
  using namespace kwk::literals;
  using K        = kumi::tuple<int, double>;

  int    ai[ 6 ] = {1, 2, 3, 4, 5, 6};
  double ad[ 6 ] = {10, 20, 30, 40, 50, 60};

  auto   m = kwk::table(kwk::source = kumi::tuple {ai, ad}, kwk::shape {2_c, 3_c}, kwk::as<K>());

  TTS_EQUAL(m.ndim, 2);
  auto g0 = kwk::get<0>(m);
  auto g1 = kwk::get<1>(m);
  TTS_EQUAL(g0.ndim, 2);
  TTS_EQUAL(g1.ndim, 2);

  int idx = 0;
  for(int i = 0; i < 2; ++i)
    for(int j = 0; j < 3; ++j)
    {
      TTS_EQUAL((g0[ i, j ]), ai[ idx ]);
      TTS_EQUAL((g1[ i, j ]), ad[ idx ]);
      ++idx;
    }
};

TTS_CASE("Build a dynamic product-kind (SoA) table from a runtime shape")
{
  using K                  = kumi::tuple<float, double>;

  std::array<float, 4>  xs = {1.f, 2.f, 3.f, 4.f};
  std::array<double, 4> ys = {10., 20., 30., 40.};
  int                   n  = 4;

  auto                  v =
      kwk::table(kwk::source = kumi::tuple {xs.data(), ys.data()}, kwk::shape {n}, kwk::as<K>());

  TTS_EQUAL(v->size(), n);
  auto fx = kwk::get<0>(v);
  auto fy = kwk::get<1>(v);
  for(int k = 0; k < n; ++k)
  {
    TTS_EQUAL(fx[ k ], xs[ static_cast<std::size_t>(k) ]);
    TTS_EQUAL(fy[ k ], ys[ static_cast<std::size_t>(k) ]);
  }
  TTS_EQUAL(fx[ 2 ], 3.f);
};

TTS_CASE("Build a product-kind (SoA) table from an array-of-structures source (vector<tuple>)")
{
  using K                                     = kumi::tuple<float, double>;

  std::vector<kumi::tuple<float, double>> aos = {
      {1.f, 10.},
      {2.f, 20.},
      {3.f, 30.},
      {4.f, 40.}
  };

  // By default a product-kind table owned from an AoS range source is transposed to SoA: each
  // field occupies its own fiber in the fresh owning region.
  auto v = kwk::table(kwk::source = aos, kwk::as<K>());

  TTS_EQUAL(v.ndim, 1);
  TTS_EQUAL(v->size(), 4);
  TTS_EQUAL(v->kind(), (kwk::as<K>()));

  auto fx = kwk::get<0>(v);
  auto fy = kwk::get<1>(v);
  TTS_EQUAL(fx->kind(), (kwk::as<float>()));
  TTS_EQUAL(fy->kind(), (kwk::as<double>()));

  for(std::size_t k = 0; k < aos.size(); ++k)
  {
    TTS_EQUAL(fx[ k ], kumi::get<0>(aos[ k ]));
    TTS_EQUAL(fy[ k ], kumi::get<1>(aos[ k ]));
  }

  // Write-through aliasing still holds across the transposed fibers.
  kwk::get<0>(v)[ 1 ] = 111.f;
  kwk::get<1>(v)[ 2 ] = 222.;
  TTS_EQUAL(kwk::get<0>(v)[ 1 ], 111.f);
  TTS_EQUAL(kwk::get<1>(v)[ 2 ], 222.);
  TTS_EQUAL(kwk::get<0>(v)[ 0 ], 1.f);
};

TTS_CASE("Build a product-kind (SoA) table from a std::array of records (AoS)")
{
  using K                                     = kumi::tuple<int, double>;

  std::array<kumi::tuple<int, double>, 3> aos = {
      kumi::tuple {1, 10.},
       kumi::tuple {2, 20.},
       kumi::tuple {3, 30.}
  };

  auto v = kwk::table(kwk::source = aos, kwk::as<K>());

  TTS_EQUAL(v->size(), 3);
  auto gi = kwk::get<0>(v);
  auto gd = kwk::get<1>(v);
  for(std::size_t k = 0; k < aos.size(); ++k)
  {
    TTS_EQUAL(gi[ k ], kumi::get<0>(aos[ k ]));
    TTS_EQUAL(gd[ k ], kumi::get<1>(aos[ k ]));
  }
};

TTS_CASE("A vector<tuple> source auto-converts to SoA even without an explicit as<K>() kind")
{
  using K            = kumi::tuple<float, double>;

  std::vector<K> aos = {
      {1.f, 10.},
      {2.f, 20.},
      {3.f, 30.},
      {4.f, 40.}
  };

  // No kwk::as<K>() is passed: the product kind is auto-deduced from the tuple element type of
  // the range source, and the owning table transposes the interleaved records to SoA fibers.
  auto v = kwk::table(kwk::source = aos);

  TTS_EQUAL(v.ndim, 1);
  TTS_EQUAL(v->size(), 4);
  TTS_TYPE_IS(std::decay_t<decltype(v->kind())>::element_type, K);

  auto fx = kwk::get<0>(v);
  auto fy = kwk::get<1>(v);
  TTS_EQUAL(fx->kind(), (kwk::as<float>()));
  TTS_EQUAL(fy->kind(), (kwk::as<double>()));

  for(std::size_t k = 0; k < aos.size(); ++k)
  {
    TTS_EQUAL(fx[ k ], kumi::get<0>(aos[ k ]));
    TTS_EQUAL(fy[ k ], kumi::get<1>(aos[ k ]));
  }

  // Write-through aliasing across the transposed fibers of the auto-deduced product kind.
  kwk::get<0>(v)[ 1 ] = 111.f;
  kwk::get<1>(v)[ 2 ] = 222.;
  TTS_EQUAL(kwk::get<0>(v)[ 1 ], 111.f);
  TTS_EQUAL(kwk::get<1>(v)[ 2 ], 222.);
};

TTS_CASE("SoA slicing re-bases each field fiber, not the whole record (audit J7)")
{
  using namespace kwk::literals;
  using K                  = kumi::tuple<float, double>;

  std::array<float, 4>  xs = {1.f, 2.f, 3.f, 4.f};
  std::array<double, 4> ys = {10., 20., 30., 40.};

  auto                  v =
      kwk::table(kwk::source = kumi::tuple {xs.data(), ys.data()}, kwk::shape {4_c}, kwk::as<K>());

  // Slice out elements [2, 4) : the float fiber shifts by 2*sizeof(float) and the double fiber by
  // 2*sizeof(double). A single re-point by 2*sizeof(record) would misplace the wider double fiber.
  auto s = v[ kwk::slicer {2, 4, 1} ];
  TTS_EQUAL(s->size(), 2);
  auto sf = kwk::get<0>(s);
  auto sd = kwk::get<1>(s);
  TTS_EQUAL(sf[ 0 ], 3.f);
  TTS_EQUAL(sf[ 1 ], 4.f);
  TTS_EQUAL(sd[ 0 ], 30.);
  TTS_EQUAL(sd[ 1 ], 40.);

  // The parent is untouched by the slice.
  TTS_EQUAL(kwk::get<0>(v)[ 0 ], 1.f);
  TTS_EQUAL(kwk::get<1>(v)[ 3 ], 40.);
};

TTS_CASE("SoA tiling re-bases each field fiber (audit J7)")
{
  using namespace kwk::literals;
  using K        = kumi::tuple<int, double>;

  int    ai[ 6 ] = {1, 2, 3, 4, 5, 6};
  double ad[ 6 ] = {10., 20., 30., 40., 50., 60.};

  auto   m = kwk::table(kwk::source = kumi::tuple {ai, ad}, kwk::shape {2_c, 3_c}, kwk::as<K>());

  // m[1] addresses the second row: the per-field fibers each advance by 3 scalars.
  auto   r = m[ 1 ];
  TTS_EQUAL(r->shape(), (kwk::shape {3_c}));
  auto rf = kwk::get<0>(r);
  auto rd = kwk::get<1>(r);
  for(int j = 0; j < 3; ++j)
  {
    TTS_EQUAL(rf[ j ], ai[ 3 + j ]);
    TTS_EQUAL(rd[ j ], ad[ 3 + j ]);
  }

  // m[0] is the first row, unshifted.
  auto r0 = m[ 0 ];
  TTS_EQUAL(kwk::get<0>(r0)[ 1 ], 2);
  TTS_EQUAL(kwk::get<1>(r0)[ 2 ], 30.);
};

TTS_CASE("Heap-owned SoA slicing/tiling borrows (no copy) and keeps write-through (audit M-F)")
{
  using namespace kwk::literals;
  using K                  = kumi::tuple<float, double>;

  // --- Slice on a 1D heap-owned product table ------------------------------------------------
  std::array<float, 4>  xs = {1.f, 2.f, 3.f, 4.f};
  std::array<double, 4> ys = {10., 20., 30., 40.};
  int                   n  = 4;

  // Runtime shape => heap-owned product table (move-only backend). Slicing must BORROW the parent's
  // heap data (re-point to data()) and re-base each field fiber via the bundle — never pass the
  // owning heap blob by value (move-only => compile error before this fix).
  auto                  v =
      kwk::table(kwk::source = kumi::tuple {xs.data(), ys.data()}, kwk::shape {n}, kwk::as<K>());
  auto s = v[ kwk::slicer {2, 4, 1} ];
  TTS_EQUAL(s->size(), 2);
  auto sf = kwk::get<0>(s);
  auto sd = kwk::get<1>(s);
  TTS_EQUAL(sf[ 0 ], 3.f);
  TTS_EQUAL(sf[ 1 ], 4.f);
  TTS_EQUAL(sd[ 0 ], 30.);
  TTS_EQUAL(sd[ 1 ], 40.);

  // Write-through aliasing into the parent's heap region (borrowed, not copied).
  sf[ 1 ] = 444.f;
  TTS_EQUAL(kwk::get<0>(v)[ 3 ], 444.f);
  TTS_EQUAL(kwk::get<0>(v)[ 0 ], 1.f);

  // --- Tile (partial index) on a 2D heap-owned product table ----------------------------------
  std::array<float, 6>  ax   = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  std::array<double, 6> ay   = {10., 20., 30., 40., 50., 60.};
  int                   rows = 2, cols = 3;

  auto                  m = kwk::table(
      kwk::source = kumi::tuple {ax.data(), ay.data()}, kwk::shape {rows, cols}, kwk::as<K>());

  // m[1] -> the second row, each field fiber re-based by 3 scalars.
  auto r = m[ 1 ];
  TTS_EQUAL(r->size(), 3);
  TTS_EQUAL(kwk::get<0>(r)[ 0 ], 4.f);
  TTS_EQUAL(kwk::get<1>(r)[ 2 ], 60.);
  TTS_EQUAL(kwk::get<0>(r)[ 2 ], 6.f);

  // Write-through from the tiled field view reaches the parent (borrowed).
  kwk::get<1>(r)[ 1 ] = 555.;
  TTS_EQUAL((kwk::get<1>(m)[ 1, 1 ]), 555.);
};

TTS_CASE("Const-storage soundness (D5): a const product source is non-writable")
{
  using namespace kwk::literals;
  using K                  = kumi::tuple<float, double>;

  std::array<float, 4>  xs = {1.f, 2.f, 3.f, 4.f};
  std::array<double, 4> ys = {10., 20., 30., 40.};

  // Owning SoA table (mutable backend) : field views are writable.
  auto                  v =
      kwk::table(kwk::source = kumi::tuple {xs.data(), ys.data()}, kwk::shape {4_c}, kwk::as<K>());
  auto fx = kwk::get<0>(v);
  TTS_EXPECT_COMPILES(fx, { fx[ 1 ] = 9.f; });
  fx[ 1 ] = 9.f;
  TTS_EQUAL(fx[ 1 ], 9.f);

  // Reaching the same owning storage through a const object turns the field views read-only
  // (the re-pointed source carries the storage's constness as a read-only borrow; no const_cast).
  auto const& cv = v;
  auto        cf = kwk::get<0>(cv);
  TTS_EXPECT_NOT_COMPILES(cf, { cf[ 1 ] = 9.f; });
  TTS_EQUAL(cf[ 1 ], 9.f);
};

TTS_CASE("get<I> supports rvalue field views (all four value categories)")
{
  using namespace kwk::literals;
  using K                  = kumi::tuple<float, double>;

  std::array<float, 4>  xs = {1.f, 2.f, 3.f, 4.f};
  std::array<double, 4> ys = {10., 20., 30., 40.};

  auto                  v =
      kwk::table(kwk::source = kumi::tuple {xs.data(), ys.data()}, kwk::shape {4_c}, kwk::as<K>());

  // lvalue and const-lvalue overloads.
  auto fl  = kwk::get<0>(v);
  auto fcl = kwk::get<0>(std::as_const(v));
  TTS_EQUAL(fl[ 0 ], 1.f);
  TTS_EQUAL(fcl[ 0 ], 1.f);

  // rvalue overload: build a throwaway table and take its field view straight away.
  auto v2 =
      kwk::table(kwk::source = kumi::tuple {xs.data(), ys.data()}, kwk::shape {4_c}, kwk::as<K>());
  auto fr = kwk::get<0>(std::move(v2));
  TTS_EQUAL(fr[ 0 ], 1.f);
  TTS_EQUAL(fr[ 3 ], 4.f);
};

TTS_CASE("Product kind : the balanced nested kind over a doubly-nested shape (the AoSoAoSoA bytes)")
{
  using namespace kwk::literals;
  // The confirmed AoSoAoSoA bytes : a BALANCED nested kind ((a, b), (c, d)) — every leaf at depth
  // 2 — over a doubly-nested static shape (4 elements, an inner 2x2 group of 4 paced by blocks of
  // 2). The readout interleaves the KIND's nesting against the SHAPE's block hierarchy, innermost
  // onto innermost :
  //   a0 a1 b0 b1 a2 a3 b2 b3 | c0 c1 d0 d1 c2 c3 d2 d3
  // 16 ints, 64 bytes.
  using K = kumi::tuple<kumi::tuple<int, int>, kumi::tuple<int, int>>;
  using S = kwk::shape_t<kwk::shape(2_c, kwk::shape(2_c))>; // the only extent is the group {2, {2}}
  auto shp = S {};
  TTS_EQUAL(shp.size(), std::size_t {4});

  std::vector<K> src;
  for(int i = 0; i < 4; ++i)
    src.push_back(kumi::tuple {
        kumi::tuple {100 + i, 200 + i},
         kumi::tuple {300 + i, 400 + i}
    });
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::soa_order);
  TTS_EQUAL(v->size(), 4u);
  TTS_EQUAL(v->kind(), (kwk::as<K>()));

  // The fiber origins are the nested group prefix : a @ 0, b @ 8, c @ 32, d @ 40.
  TTS_EQUAL(v->topology().offset<0>(), 0u);
  TTS_EQUAL(v->topology().offset<1>(), 8u);
  TTS_EQUAL(v->topology().offset<2>(), 32u);
  TTS_EQUAL(v->topology().offset<3>(), 40u);

  // The physical byte layout is EXACTLY the confirmed interleaving : leaf J of element e sits at
  // origin_J + (e / 2) * 16 + (e % 2) * 4 (whole inner blocks pace the inner record's aligned
  // 2-element footprint of 16, the within-block offset paces the leaf).
  std::size_t const origin[ 4 ] = {0, 8, 32, 40};
  auto const*       b           = reinterpret_cast<unsigned char const*>(v->storage().data());
  for(int e = 0; e < 4; ++e)
    for(int j = 0; j < 4; ++j)
    {
      std::size_t const off = origin[ j ] + (std::size_t(e) / 2) * 16 + (std::size_t(e) % 2) * 4;
      TTS_EQUAL(*reinterpret_cast<int const*>(b + off), 100 * (j + 1) + e);
    }

  // The readback mirrors the layout : v[i0, i1] is element e = i0 * 2 + i1 (C order over the flat
  // axes [2, 2]).
  for(int i0 = 0; i0 < 2; ++i0)
    for(int i1 = 0; i1 < 2; ++i1)
    {
      int const  e = i0 * 2 + i1;
      auto const r = v[ i0, i1 ];
      TTS_EQUAL(kumi::get<0>(kumi::get<0>(r)), 100 + e);
      TTS_EQUAL(kumi::get<1>(kumi::get<0>(r)), 200 + e);
      TTS_EQUAL(kumi::get<0>(kumi::get<1>(r)), 300 + e);
      TTS_EQUAL(kumi::get<1>(kumi::get<1>(r)), 400 + e);
    }

  // Write through the nested proxy aliases the pinned bytes : element 3, leaf c @
  // 32 + (3 / 2) * 16 + (3 % 2) * 4 = 52.
  kumi::get<0>(kumi::get<1>(v[ 1, 1 ])) = -7;
  TTS_EQUAL(*reinterpret_cast<int const*>(b + 52), -7);
  kumi::get<0>(kumi::get<1>(v[ 1, 1 ])) = 303; // restore
};

TTS_CASE("Product kind : field views over the balanced nested kind (the kept nested readout)")
{
  using namespace kwk::literals;
  using K            = kumi::tuple<kumi::tuple<int, int>, kumi::tuple<int, int>>;
  using S            = kwk::shape_t<kwk::shape(2_c, kwk::shape(2_c))>;
  auto           shp = S {};

  std::vector<K> src;
  for(int i = 0; i < 4; ++i)
    src.push_back(kumi::tuple {
        kumi::tuple {100 + i, 200 + i},
         kumi::tuple {300 + i, 400 + i}
    });
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::soa_order);

  // A field view of the nested parent KEEPS the parent's nested axes whole, and its bare fiber
  // paces the field's leaf — the read is the parent's NESTED per-leaf readout re-based by the
  // leaf's origin (the same formula the bundle's `get<J>` uses). Leaf J of element e sits at
  // origin_J + (e / 2) * 16 + (e % 2) * 4 (the parent's confirmed bytes), so the re-based field
  // view paces (e / 2) * 16 + (e % 2) * 4 — the single-`W` walk (pitch 32) would miss element 2.
  std::size_t const origin[ 4 ]  = {0, 8, 32, 40};
  auto* const       b            = reinterpret_cast<unsigned char*>(v->storage().data());

  // Per-leaf, the leaf index a compile-time fact : the read, the aliasing and the write-through
  // of field view J, plus a sub-view of the field view (the rebase shift is the PARENT's
  // per-leaf readout at the view's own leaf).
  auto              field_view_J = [ & ]<std::size_t J>()
  {
    auto fv = kwk::get<J>(v);
    TTS_EQUAL(fv->kind(), (kwk::as<int>()));
    TTS_EQUAL(fv->size(), 4u);
    TTS_TYPE_IS((std::remove_cvref_t<decltype(fv->topology())>), (kwk::fiber_t<int, 0, J>));
    for(int i0 = 0; i0 < 2; ++i0)
      for(int i1 = 0; i1 < 2; ++i1)
      {
        int const e     = i0 * 2 + i1;
        int const value = 100 * int(J + 1) + e;
        // The value, and the ALIAS : the view's element addresses the parent's pinned byte.
        TTS_EQUAL((fv[ i0, i1 ]), value);
        std::size_t const off = origin[ J ] + (std::size_t(e) / 2) * 16 + (std::size_t(e) % 2) * 4;
        TTS_EQUAL(reinterpret_cast<std::uintptr_t>(&fv[ i0, i1 ]) -
                      reinterpret_cast<std::uintptr_t>(b),
                  off);
        // Write-through aliases the parent's byte.
        fv[ i0, i1 ] = -111;
        TTS_EQUAL(*reinterpret_cast<int*>(b + off), -111);
        fv[ i0, i1 ] = value; // restore
        TTS_EQUAL(*reinterpret_cast<int*>(b + off), value);
      }
    // fv[1] starts at element 2 : the rebase shift is the parent's per-leaf readout at leaf J —
    // (2 / 2) * 16 + (2 % 2) * 4 = 16 (the single-`W` walk would give 32).
    auto      sv = fv[ 1 ];
    int const v2 = 100 * int(J + 1) + 2;
    int const v3 = 100 * int(J + 1) + 3;
    TTS_EQUAL(sv->size(), 2u);
    TTS_EQUAL(reinterpret_cast<std::uintptr_t>(&sv[ 0 ]) - reinterpret_cast<std::uintptr_t>(b),
              origin[ J ] + 16);
    TTS_EQUAL((sv[ 0 ]), v2);
    TTS_EQUAL((sv[ 1 ]), v3);
    sv[ 0 ] = -222;
    TTS_EQUAL(*reinterpret_cast<int*>(b + origin[ J ] + 16), -222);
    sv[ 0 ] = v2; // restore
  };
  field_view_J.template operator()<0>();
  field_view_J.template operator()<1>();
  field_view_J.template operator()<2>();
  field_view_J.template operator()<3>();

  // A const parent : the field view is read-only, and a sub-view of it carries the (const) fiber
  // verbatim through the bag.
  auto const&           cv  = v;
  auto                  cf  = kwk::get<2>(cv);
  auto const            idx = kumi::tuple {0, 0};
  TTS_EXPECT_NOT_COMPILES(cf, { cf[ idx ] = 9; });
  auto cs = cf[ 1 ];
  TTS_EQUAL((cs[ 0 ]), 302);
  TTS_EQUAL((cs[ 1 ]), 303);
};

TTS_CASE(
    "Product kind : a depth-3 balanced nested kind over a doubly-nested shape (the L=0 collapse)")
{
  using namespace kwk::literals;
  // The kind is THREE levels deep (every leaf at depth 3) but the shape provides only TWO block
  // levels (block_count 2). The nested readout paces the kind's nesting against the shape's block
  // hierarchy innermost onto innermost, so the extra kind level has no block level to pace
  // against : the walk bottoms out at L = 0 and the depth-2 sub-record reads as its flat leaves.
  // The bytes must still tile the region exactly — no gap, no overlap.
  using K  = kumi::tuple<kumi::tuple<kumi::tuple<int, int>, kumi::tuple<int, int>>,
                         kumi::tuple<kumi::tuple<int, int>, kumi::tuple<int, int>>>;
  using S  = kwk::shape_t<kwk::shape(2_c, kwk::shape(2_c))>;
  auto shp = S {};
  TTS_EQUAL(shp.size(), std::size_t {4});

  std::vector<K> src;
  for(int i = 0; i < 4; ++i)
    src.push_back(kumi::tuple {
        kumi::tuple {kumi::tuple {100 + i, 200 + i}, kumi::tuple {300 + i, 400 + i}},
        kumi::tuple {kumi::tuple {500 + i, 600 + i}, kumi::tuple {700 + i, 800 + i}}
    });
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::soa_order);
  TTS_EQUAL(v->size(), 4u);
  TTS_EQUAL(v->kind(), (kwk::as<K>()));

  // The fiber origins are the nested group prefix at the L=0 collapse : the first top group's
  // leaves pace the 2-element inner block (8-byte pitch), the second top group's region (64 bytes
  // over the 4-element outer block) follows.
  TTS_EQUAL(v->topology().offset<0>(), 0u);
  TTS_EQUAL(v->topology().offset<3>(), 24u);
  TTS_EQUAL(v->topology().offset<4>(), 64u);
  TTS_EQUAL(v->topology().offset<7>(), 88u);

  // The physical bytes : leaf J of element e sits at (J/4)*64 + (J%4)*8 + (e/2)*32 + (e%2)*4 —
  // the top group paces the 4-element outer block (64), the within-group offset paces the
  // 2-element inner block (32) and the leaf (4). 8 leaves x 4 elements x 4 bytes = 128 bytes.
  auto* b = reinterpret_cast<unsigned char*>(v->storage().data());
  for(int e = 0; e < 4; ++e)
    for(int j = 0; j < 8; ++j)
    {
      std::size_t const off = (std::size_t(j) / 4) * 64 + (std::size_t(j) % 4) * 8 +
                              (std::size_t(e) / 2) * 32 + (std::size_t(e) % 2) * 4;
      TTS_EQUAL(*reinterpret_cast<int const*>(b + off), 100 * (j + 1) + e);
    }

  // The readback mirrors the layout : v[i0, i1] is element e = i0 * 2 + i1 (C order over the flat
  // axes [2, 2]), the nested proxy mirroring the kind's three levels.
  for(int i0 = 0; i0 < 2; ++i0)
    for(int i1 = 0; i1 < 2; ++i1)
    {
      int const  e = i0 * 2 + i1;
      auto const r = v[ i0, i1 ];
      TTS_EQUAL(kumi::get<0>(kumi::get<0>(kumi::get<0>(r))), 100 + e);
      TTS_EQUAL(kumi::get<1>(kumi::get<0>(kumi::get<0>(r))), 200 + e);
      TTS_EQUAL(kumi::get<0>(kumi::get<1>(kumi::get<0>(r))), 300 + e);
      TTS_EQUAL(kumi::get<1>(kumi::get<1>(kumi::get<0>(r))), 400 + e);
      TTS_EQUAL(kumi::get<0>(kumi::get<0>(kumi::get<1>(r))), 500 + e);
      TTS_EQUAL(kumi::get<1>(kumi::get<0>(kumi::get<1>(r))), 600 + e);
      TTS_EQUAL(kumi::get<0>(kumi::get<1>(kumi::get<1>(r))), 700 + e);
      TTS_EQUAL(kumi::get<1>(kumi::get<1>(kumi::get<1>(r))), 800 + e);
    }

  // A field view of a deep leaf (the first leaf of the SECOND top group) keeps the parent's nested
  // readout whole : it paces (e/2)*32 + (e%2)*4 re-based by the leaf's origin (64), and a sub-view
  // of it re-bases by the PARENT's per-leaf readout at the view's own leaf (element 2 -> 32).
  auto fv = kwk::get<4>(v);
  TTS_EQUAL(fv->kind(), (kwk::as<int>()));
  TTS_TYPE_IS((std::remove_cvref_t<decltype(fv->topology())>), (kwk::fiber_t<int, 0, 4>));
  for(int i0 = 0; i0 < 2; ++i0)
    for(int i1 = 0; i1 < 2; ++i1)
    {
      int const e     = i0 * 2 + i1;
      int const value = 500 + e;
      TTS_EQUAL((fv[ i0, i1 ]), value);
      std::size_t const off = 64 + (std::size_t(e) / 2) * 32 + (std::size_t(e) % 2) * 4;
      TTS_EQUAL(reinterpret_cast<std::uintptr_t>(&fv[ i0, i1 ]) -
                    reinterpret_cast<std::uintptr_t>(b),
                off);
      fv[ i0, i1 ] = -111;
      TTS_EQUAL(*reinterpret_cast<int*>(b + off), -111);
      fv[ i0, i1 ] = value; // restore
    }
  auto sv = fv[ 1 ]; // element 2 : the rebase shift is the parent's per-leaf readout = 32
  TTS_EQUAL(sv->size(), 2u);
  TTS_EQUAL(reinterpret_cast<std::uintptr_t>(&sv[ 0 ]) - reinterpret_cast<std::uintptr_t>(b), 96u);
  TTS_EQUAL((sv[ 0 ]), 502);
  TTS_EQUAL((sv[ 1 ]), 503);
  sv[ 0 ] = -222;
  TTS_EQUAL(*reinterpret_cast<int*>(b + 96), -222);
  sv[ 0 ] = 502; // restore
};

TTS_CASE("Product kind : the balanced nested kind is order-invariant (the readout ignores the "
         "field slot)")
{
  using namespace kwk::literals;
  using K            = kumi::tuple<kumi::tuple<int, int>, kumi::tuple<int, int>>;
  using S            = kwk::shape_t<kwk::shape(2_c, kwk::shape(2_c))>;
  auto           shp = S {};

  std::vector<K> src;
  for(int i = 0; i < 4; ++i)
    src.push_back(kumi::tuple {
        kumi::tuple {100 + i, 200 + i},
         kumi::tuple {300 + i, 400 + i}
    });

  auto v_soa =
      kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::soa_order);
  auto v_aos =
      kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::aos_order);
  auto v_aosoa =
      kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::aosoa_order);

  // The nested readout is keyed on (kind nesting, shape block hierarchy) — the field axis' slot
  // never enters the walk — so the three arrangements lay the same balanced nested kind over the
  // nested shape byte-for-byte identically.
  auto const* b_soa   = reinterpret_cast<unsigned char const*>(v_soa->storage().data());
  auto const* b_aos   = reinterpret_cast<unsigned char const*>(v_aos->storage().data());
  auto const* b_aosoa = reinterpret_cast<unsigned char const*>(v_aosoa->storage().data());
  for(std::size_t k = 0; k < 64; ++k)
  {
    TTS_EQUAL(b_aos[ k ], b_soa[ k ]);
    TTS_EQUAL(b_aosoa[ k ], b_soa[ k ]);
  }

  // And all three match the confirmed AoSoAoSoA interleaving : leaf J of element e at
  // origin_J + (e/2)*16 + (e%2)*4, origins {0, 8, 32, 40}.
  std::size_t const origin[ 4 ] = {0, 8, 32, 40};
  for(int e = 0; e < 4; ++e)
    for(int j = 0; j < 4; ++j)
    {
      std::size_t const off = origin[ j ] + (std::size_t(e) / 2) * 16 + (std::size_t(e) % 2) * 4;
      TTS_EQUAL(*reinterpret_cast<int const*>(b_soa + off), 100 * (j + 1) + e);
      TTS_EQUAL(*reinterpret_cast<int const*>(b_aos + off), 100 * (j + 1) + e);
      TTS_EQUAL(*reinterpret_cast<int const*>(b_aosoa + off), 100 * (j + 1) + e);
    }
};

TTS_CASE("Product kind : the unbalanced nested kind over a nested shape reads the nested readout")
{
  using namespace kwk::literals;
  // A scalar leaf beside a nested pair : the leaves sit at different depths (1 and 2), so the
  // kind is NOT balanced — but the nested readout's gate is keyed on (the kind carries a nested
  // element, the shape carries a block hierarchy of depth >= 2), not on the balance : the space
  // paces its top-level elements (the int, the pair) against the shape's two block levels (2,
  // then 4), innermost onto innermost.
  using K  = kumi::tuple<int, kumi::tuple<int, int>>;
  using S  = kwk::shape_t<kwk::shape(2_c, kwk::shape(2_c))>;
  auto shp = S {};
  TTS_EQUAL(shp.size(), std::size_t {4});

  std::vector<K> src;
  for(int i = 0; i < 4; ++i)
    src.push_back(kumi::tuple {
        100 + i, kumi::tuple {200 + i, 300 + i}
    });
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::soa_order);
  TTS_EQUAL(v->size(), 4u);
  TTS_EQUAL(v->kind(), (kwk::as<K>()));

  // The nested readout : the int paces 2-element sub-blocks of 8 bytes (16 over the 4-element
  // block), the pair its 16-byte sub-blocks (32 over the block) — one 4-element block is 48
  // bytes. Origins {0, 16, 24} ; leaf J of element e at origin_J + (e/4)*48 + (e%4)/2 * the
  // leaf's sub-block footprint (8 for the int, 16 for the pair's leaves) + (e%4)%2*4.
  TTS_EQUAL(v->topology().offset<0>(), 0u);
  TTS_EQUAL(v->topology().offset<1>(), 16u);
  TTS_EQUAL(v->topology().offset<2>(), 24u);
  std::size_t const origin[ 3 ] = {0, 16, 24};
  std::size_t const pitch[ 3 ]  = {8, 16, 16};
  auto const*       b           = reinterpret_cast<unsigned char const*>(v->storage().data());
  for(int e = 0; e < 4; ++e)
    for(int j = 0; j < 3; ++j)
    {
      std::size_t const off = origin[ j ] + (std::size_t(e) / 4) * 48 +
                              (std::size_t(e) % 4) / 2 * pitch[ j ] + (std::size_t(e) % 4) % 2 * 4;
      TTS_EQUAL(*reinterpret_cast<int const*>(b + off), 100 * (j + 1) + e);
    }

  // Readback : v[i0, i1] is element e = i0 * 2 + i1 (C order over the flat axes [2, 2]).
  for(int i0 = 0; i0 < 2; ++i0)
    for(int i1 = 0; i1 < 2; ++i1)
    {
      int const  e = i0 * 2 + i1;
      auto const r = v[ i0, i1 ];
      TTS_EQUAL(kumi::get<0>(r), 100 + e);
      TTS_EQUAL(kumi::get<0>(kumi::get<1>(r)), 200 + e);
      TTS_EQUAL(kumi::get<1>(kumi::get<1>(r)), 300 + e);
    }
};

TTS_CASE("Product kind : the balanced nested kind over a two-outer-extent shape (the nested "
         "readout across tiles)")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<kumi::tuple<int, int>, kumi::tuple<int, int>>;
  // A 2x2 grid of 2x2 inner groups : 16 elements, flat axes [i0, i1, t0, t1]. The inner group
  // {2, {2}} provides the same two block levels as the one-axis baseline shape, now under two
  // outer extents — the nested readout paces the kind's nesting against the block hierarchy
  // exactly as before, so the leaf origins are the baseline ones and the outer extents only add
  // the block count to the walk.
  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, kwk::shape {2_c}}
  };
  TTS_EQUAL(shp.size(), std::size_t {16});

  std::vector<K> src;
  for(int i = 0; i < 16; ++i)
    src.push_back(kumi::tuple {
        kumi::tuple {100 + i, 200 + i},
         kumi::tuple {300 + i, 400 + i}
    });
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::soa_order);
  TTS_EQUAL(v->size(), 16u);
  TTS_EQUAL(v->kind(), (kwk::as<K>()));

  // The leaf origins are a fact of the kind's nesting and the block hierarchy — independent of
  // the element count, the baseline shape's {0, 8, 32, 40}.
  TTS_EQUAL(v->topology().offset<0>(), 0u);
  TTS_EQUAL(v->topology().offset<1>(), 8u);
  TTS_EQUAL(v->topology().offset<2>(), 32u);
  TTS_EQUAL(v->topology().offset<3>(), 40u);

  // Leaf J of element e sits at origin_J + (e/4)*64 + (e%4)/2*16 + (e%4)%2*4 : the 4-element
  // inner group paces the record's 64-byte region, the 2-element inner block paces the top
  // group's 16-byte region, the leaf paces its own size. 16 elements x 4 leaves x 4 bytes =
  // 256 bytes.
  std::size_t const origin[ 4 ] = {0, 8, 32, 40};
  auto*             b           = reinterpret_cast<unsigned char*>(v->storage().data());
  for(int e = 0; e < 16; ++e)
    for(int j = 0; j < 4; ++j)
    {
      std::size_t const off = origin[ j ] + (std::size_t(e) / 4) * 64 +
                              (std::size_t(e) % 4) / 2 * 16 + (std::size_t(e) % 4) % 2 * 4;
      TTS_EQUAL(*reinterpret_cast<int const*>(b + off), 100 * (j + 1) + e);
    }

  // The readback mirrors the layout : v[i0, i1, t0, t1] is element e = i0*8 + i1*4 + t0*2 + t1
  // (C order over the flat axes [2, 2, 2, 2]).
  for(int i0 = 0; i0 < 2; ++i0)
    for(int i1 = 0; i1 < 2; ++i1)
      for(int t0 = 0; t0 < 2; ++t0)
        for(int t1 = 0; t1 < 2; ++t1)
        {
          int const  e = i0 * 8 + i1 * 4 + t0 * 2 + t1;
          auto const r = v[ i0, i1, t0, t1 ];
          TTS_EQUAL(kumi::get<0>(kumi::get<0>(r)), 100 + e);
          TTS_EQUAL(kumi::get<1>(kumi::get<0>(r)), 200 + e);
          TTS_EQUAL(kumi::get<0>(kumi::get<1>(r)), 300 + e);
          TTS_EQUAL(kumi::get<1>(kumi::get<1>(r)), 400 + e);
        }

  // A field view of a leaf KEEPS the parent's nested readout whole : it paces (e/4)*64 +
  // (e%4)/2*16 + (e%4)%2*4 re-based by the leaf's origin, and a tile of it (fv[1], the second
  // outer row) re-bases by the PARENT's per-leaf readout at the tile offset (element 8 -> 128)
  // and paces the SAME nested walk over its own (still nested) 8-element shape.
  auto field_view_J = [ & ]<std::size_t J>()
  {
    auto fv = kwk::get<J>(v);
    TTS_EQUAL(fv->kind(), (kwk::as<int>()));
    TTS_TYPE_IS((std::remove_cvref_t<decltype(fv->topology())>), (kwk::fiber_t<int, 0, J>));
    for(int i0 = 0; i0 < 2; ++i0)
      for(int i1 = 0; i1 < 2; ++i1)
        for(int t0 = 0; t0 < 2; ++t0)
          for(int t1 = 0; t1 < 2; ++t1)
          {
            int const e     = i0 * 8 + i1 * 4 + t0 * 2 + t1;
            int const value = 100 * int(J + 1) + e;
            TTS_EQUAL((fv[ i0, i1, t0, t1 ]), value);
            std::size_t const off = origin[ J ] + (std::size_t(e) / 4) * 64 +
                                    (std::size_t(e) % 4) / 2 * 16 + (std::size_t(e) % 4) % 2 * 4;
            TTS_EQUAL(reinterpret_cast<std::uintptr_t>(&fv[ i0, i1, t0, t1 ]) -
                          reinterpret_cast<std::uintptr_t>(b),
                      off);
            fv[ i0, i1, t0, t1 ] = -111;
            TTS_EQUAL(*reinterpret_cast<int*>(b + off), -111);
            fv[ i0, i1, t0, t1 ] = value; // restore
          }
    // The tile : 8 elements (flat axes [2, 2, 2]), the nested readout over the tile's own shape
    // {2, {2, {2}}} — the same block hierarchy as the parent, re-based by 128. A tile of that
    // (fv[1][1]) lands on the tile's inner-group boundary (a full doubly-nested group remainder)
    // and is pinned in the slicing case below.
    auto ft = fv[ 1 ];
    TTS_EQUAL(ft->size(), 8u);
    for(int i1 = 0; i1 < 2; ++i1)
      for(int t0i = 0; t0i < 2; ++t0i)
        for(int t1 = 0; t1 < 2; ++t1)
        {
          int const x     = i1 * 4 + t0i * 2 + t1;
          int const value = 100 * int(J + 1) + 8 + x;
          TTS_EQUAL((ft[ i1, t0i, t1 ]), value);
          std::size_t const off = origin[ J ] + 128 + (std::size_t(x) / 4) * 64 +
                                  (std::size_t(x) % 4) / 2 * 16 + (std::size_t(x) % 4) % 2 * 4;
          TTS_EQUAL(reinterpret_cast<std::uintptr_t>(&ft[ i1, t0i, t1 ]) -
                        reinterpret_cast<std::uintptr_t>(b),
                    off);
          ft[ i1, t0i, t1 ] = -222;
          TTS_EQUAL(*reinterpret_cast<int*>(b + off), -222);
          ft[ i1, t0i, t1 ] = value; // restore
        }
  };
  field_view_J.template operator()<0>();
  field_view_J.template operator()<2>();
};

TTS_CASE("Product kind : slicing the nested space (a tile keeps the nested readout, a deep tile "
         "drops it)")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<kumi::tuple<int, int>, kumi::tuple<int, int>>;
  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, kwk::shape {2_c}}
  };

  std::vector<K> src;
  for(int i = 0; i < 16; ++i)
    src.push_back(kumi::tuple {
        kumi::tuple {100 + i, 200 + i},
         kumi::tuple {300 + i, 400 + i}
    });
  auto v  = kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::soa_order);

  // v[0] : the first outer row — 8 elements. The cut does not reach the inner group (G = 2 outer
  // axes, 1 consumed), so the tile KEEPS its nesting (shape {2, {2, {2}}}, still a static nested
  // reading) and re-derives its axes over the tile shape — the nested readout over the tile's own
  // block hierarchy.
  auto t0 = v[ 0 ];
  TTS_EQUAL(t0->size(), 8u);
  TTS_CONSTEXPR_EQUAL((kwk::is_static_nested_v<std::remove_cvref_t<decltype(t0->shape())>>), true);
  for(int i1 = 0; i1 < 2; ++i1)
    for(int t0i = 0; t0i < 2; ++t0i)
      for(int t1 = 0; t1 < 2; ++t1)
      {
        int const  e = i1 * 4 + t0i * 2 + t1;
        auto const r = t0[ i1, t0i, t1 ];
        TTS_EQUAL(kumi::get<0>(kumi::get<0>(r)), 100 + e);
        TTS_EQUAL(kumi::get<1>(kumi::get<1>(r)), 400 + e);
      }

  // v[1] : the second outer row — the same nested tile, re-based by the parent's per-leaf readout
  // at element 8 (128 bytes per leaf).
  auto t1row = v[ 1 ];
  TTS_EQUAL(t1row->size(), 8u);
  TTS_CONSTEXPR_EQUAL((kwk::is_static_nested_v<std::remove_cvref_t<decltype(t1row->shape())>>),
                      true);
  for(int i1 = 0; i1 < 2; ++i1)
    for(int t0i = 0; t0i < 2; ++t0i)
      for(int t1i = 0; t1i < 2; ++t1i)
      {
        int const  e = 8 + i1 * 4 + t0i * 2 + t1i;
        auto const r = t1row[ i1, t0i, t1i ];
        TTS_EQUAL(kumi::get<0>(kumi::get<0>(r)), 100 + e);
        TTS_EQUAL(kumi::get<1>(kumi::get<1>(r)), 400 + e);
      }

  // v[0][0] : the cut lands on the inner group's boundary — the remainder is the FULL inner
  // group, kept as a group : the sub-view shape is the inner group wrapped as a sole top-level
  // extent (the parent's block hierarchy, two 2-blocks interleaved per group). The nested walk
  // paces the record's 64-byte region over the group, so every value reads at the parent's
  // bytes — including the second 2-block, which a flat remainder would mis-read.
  using t00_shp = kwk::shape_t<kwk::shape(2_c, kwk::shape(2_c))>;
  auto t00      = v[ 0 ][ 0 ];
  TTS_EQUAL(t00->size(), 4u);
  TTS_TYPE_IS((std::remove_cvref_t<decltype(t00->shape())>), (t00_shp));
  TTS_CONSTEXPR_EQUAL((kwk::is_static_nested_v<t00_shp>), true);
  for(int t0i = 0; t0i < 2; ++t0i)
    for(int t1 = 0; t1 < 2; ++t1)
    {
      int const  x = t0i * 2 + t1;
      auto const r = t00[ t0i, t1 ];
      TTS_EQUAL(kumi::get<0>(kumi::get<0>(r)), 100 + x);
      TTS_EQUAL(kumi::get<1>(kumi::get<1>(r)), 400 + x);
    }

  // A deep tile of the wrapped group (K > G = 0) is a flat 2-element run re-based at the
  // group's second 2-block : elements 2, 3.
  auto t001 = t00[ 1 ];
  TTS_EQUAL(t001->size(), 2u);
  TTS_EQUAL(kumi::get<0>(kumi::get<0>(t001[ 0 ])), 102);
  TTS_EQUAL(kumi::get<1>(kumi::get<1>(t001[ 1 ])), 403);

  // v[1][1] : the same wrapped-group tile, re-based at element 12 (the parent's per-leaf
  // readout there) — all four values at the parent's bytes.
  auto t11 = v[ 1 ][ 1 ];
  TTS_EQUAL(t11->size(), 4u);
  TTS_TYPE_IS((std::remove_cvref_t<decltype(t11->shape())>), (t00_shp));
  for(int t0i = 0; t0i < 2; ++t0i)
    for(int t1 = 0; t1 < 2; ++t1)
    {
      int const  x = 12 + t0i * 2 + t1;
      auto const r = t11[ t0i, t1 ];
      TTS_EQUAL(kumi::get<0>(kumi::get<0>(r)), 100 + x);
      TTS_EQUAL(kumi::get<1>(kumi::get<1>(r)), 400 + x);
    }

  // A field view's tile keeps the PARENT's axes whole (the kept nested readout) : fv[1] paces the
  // second outer row over its own nested shape, re-based by the leaf's own readout at element 8.
  auto fv = kwk::get<2>(v); // leaf c, origin 32
  auto ft = fv[ 1 ];
  TTS_EQUAL(ft->size(), 8u);
  TTS_TYPE_IS((std::remove_cvref_t<decltype(ft->topology())>), (kwk::fiber_t<int, 0, 2>));
  for(int i1 = 0; i1 < 2; ++i1)
    for(int t0i = 0; t0i < 2; ++t0i)
      for(int t1 = 0; t1 < 2; ++t1)
      {
        int const x = i1 * 4 + t0i * 2 + t1;
        TTS_EQUAL((ft[ i1, t0i, t1 ]), 300 + 8 + x);
      }

  // A tile of the tile (fv[1][1]) : the cut lands on the tile's inner-group boundary — the
  // remainder is the tile's inner group, kept as a group (the wrapped-group shape above),
  // re-based at element 12 : elements 12..15 at the parent's bytes.
  auto ft1 = ft[ 1 ];
  TTS_EQUAL(ft1->size(), 4u);
  TTS_TYPE_IS((std::remove_cvref_t<decltype(ft1->shape())>), (t00_shp));
  for(int t0i = 0; t0i < 2; ++t0i)
    for(int t1 = 0; t1 < 2; ++t1)
    {
      int const x = 12 + t0i * 2 + t1;
      TTS_EQUAL((ft1[ t0i, t1 ]), 300 + x);
    }
};
