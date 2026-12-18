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
#include <string>
#include <vector>

//==================================================================================================
// Managed views : a `kwk::view` / `kwk::table` over a collection derives its bag from the
// collection's own components (kind, the stored order, shape, and the whole accessor pipeline
// verbatim), the user's options overwrite them only where compatible, and the storage is
// borrowed (view) or filled (table). The pipeline is the unit of addressing replacement (a single
// stage is rejected), the incompatible kind / order / shape fail a static_assert, and the runtime
// residuals (a dynamic-shape canonicality / region fit, a non-canonical user stride) fail a
// KIWAKU_ASSUME.
//==================================================================================================

TTS_CASE("Managed view : a view over a collection borrows the base's region")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  coll     = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});

  // No user option : the kind / order / shape / traversal all ride from the base.
  auto  v        = kwk::view(kwk::source = coll);
  TTS_TYPE_IS(std::remove_cvref_t<decltype(v)>::value_type, float);
  TTS_TYPE_IS(std::remove_cvref_t<decltype(v->shape())>,
              std::remove_cvref_t<decltype(coll->shape())>);
  TTS_EQUAL(v.ndim, 2);
  TTS_EQUAL(v->size(), kwk::config::size_type {6});

  for(std::size_t i = 0; i < 2; ++i)
    for(std::size_t j = 0; j < 3; ++j) TTS_EQUAL((v[ i, j ]), ref[ i * 3 + j ]);

  // One shared region : writes go straight through to the base's storage.
  v[ 1, 2 ] = 42.f;
  TTS_EQUAL((coll[ 1, 2 ]), 42.f);
  TTS_EQUAL(ref[ 5 ], 42.f);
};

TTS_CASE("Managed view : a re-shape re-interprets the same region")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  coll     = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});

  auto  v        = kwk::view(kwk::source = coll, kwk::shape {3_c, 2_c});
  TTS_EQUAL(v.ndim, 2);
  for(std::size_t i = 0; i < 3; ++i)
    for(std::size_t j = 0; j < 2; ++j) TTS_EQUAL((v[ i, j ]), ref[ i * 2 + j ]);
};

TTS_CASE("Managed view : the boundary rides from the base, a user pipeline replaces it")
{
  using namespace kwk::literals;

  float ref[ 3 ] = {1.f, 2.f, 3.f};
  auto  base     = kwk::view(kwk::source = ref, kwk::shape {3_c}, kwk::clamp);

  // Inherited : the base's whole pipeline rides verbatim, the out-of-range reads clamp as the
  // base's boundary does.
  auto  v        = kwk::view(kwk::source = base);
  TTS_EQUAL(v[ -1 ], 1.f);
  TTS_EQUAL(v[ 3 ], 3.f);

  // The whole-pipeline override : mirror replaces the base's clamp. Mirror over extent 3 folds
  // on period 2*(E-1) = 4 : -1 and 3 both land on 1, -2 on 2, 4 on 0.
  auto w =
      kwk::view(kwk::source = base, kwk::__::pipeline = kwk::pipeline(kwk::mirror, kwk::affine));
  TTS_EQUAL(w[ -1 ], 2.f);
  TTS_EQUAL(w[ 3 ], 2.f);
  TTS_EQUAL(w[ -2 ], 3.f);
  TTS_EQUAL(w[ 4 ], 1.f);
};

TTS_CASE("Managed view : an extend base keeps the base's shape (the halo is not exposed)")
{
  using namespace kwk::literals;

  // Shape 5 over a 9-element buffer : the extend<2> halo is a boundary detail, not shape.
  float halo[ 9 ] = {0.f, 1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f, 8.f};
  auto  base      = kwk::view(kwk::source = halo, kwk::shape {5_c}, kwk::extend<2>);

  auto  v         = kwk::view(kwk::source = base);
  TTS_TYPE_IS(std::remove_cvref_t<decltype(v->shape())>,
              std::remove_cvref_t<decltype(base->shape())>);
  TTS_EQUAL(v->size(), kwk::config::size_type {5});
  for(std::size_t i = 0; i < 5; ++i) TTS_EQUAL(v[ i ], halo[ i ]);

  // The boundary rides too : the widened domain (E + 2N) is still enumerated.
  std::size_t count = 0;
  for(auto i: v->indexes(0))
  {
    float const expected = (static_cast<std::ptrdiff_t>(i) < 7) ? halo[ i ] : halo[ 6 ];
    TTS_EQUAL(v[ i ], expected);
    ++count;
  }
  TTS_EQUAL(count, 9u);
};

TTS_CASE("Managed view : a product (SoA) base rides its kind and order")
{
  using namespace kwk::literals;
  using K            = kumi::tuple<float, double>;

  std::vector<K> src = {
      {1.f, 10.},
      {2.f, 20.},
      {3.f, 30.},
      {4.f, 40.}
  };
  auto sa = kwk::table(kwk::source = src); // auto-SoA over the record range

  auto v  = kwk::view(kwk::source = sa);
  TTS_TYPE_IS(std::remove_cvref_t<decltype(v)>::value_type, K);
  TTS_EQUAL(v->kind(), (kwk::as<K>()));
  TTS_EQUAL(v->size(), kwk::config::size_type {4});

  auto fx = kwk::get<0>(v);
  auto fy = kwk::get<1>(v);
  for(std::size_t k = 0; k < 4; ++k)
  {
    TTS_EQUAL(fx[ k ], kumi::get<0>(src[ k ]));
    TTS_EQUAL(fy[ k ], kumi::get<1>(src[ k ]));
  }

  // One shared region : a write through the view moves the base's own fiber (the base's
  // table owns its storage, so the write is seen on the base, not on the original records).
  fx[ 2 ] = 7.f;
  TTS_EQUAL((kwk::get<0>(sa))[ 2 ], 7.f);
  TTS_EQUAL(kumi::get<0>(src[ 2 ]), 3.f);
};

TTS_CASE("Managed view : a product (AoS) base rides its interleaved order")
{
  using namespace kwk::literals;
  using K            = kumi::tuple<int, double>;

  std::vector<K> src = {
      {1, 10.},
      {2, 20.},
      {3, 30.},
      {4, 40.}
  };
  auto aos = kwk::table(
      kwk::source = src, kwk::of_shape = kwk::shape {4_c}, kwk::storage_order = kwk::order::aos);

  auto v = kwk::view(kwk::source = aos);
  TTS_TYPE_IS(std::remove_cvref_t<decltype(v)>::value_type, K);
  TTS_EQUAL(v->size(), kwk::config::size_type {4});

  auto fi = kwk::get<0>(v);
  auto fd = kwk::get<1>(v);
  for(std::size_t k = 0; k < 4; ++k)
  {
    TTS_EQUAL(fi[ k ], kumi::get<0>(src[ k ]));
    TTS_EQUAL(fd[ k ], kumi::get<1>(src[ k ]));
  }
};

TTS_CASE("Managed table : a table over a product base owns a byte copy")
{
  using namespace kwk::literals;
  using K            = kumi::tuple<float, double>;

  std::vector<K> src = {
      {1.f, 10.},
      {2.f, 20.},
      {3.f, 30.},
      {4.f, 40.}
  };
  auto sa = kwk::table(kwk::source = src);

  auto t  = kwk::table(kwk::source = sa);
  TTS_EQUAL(t->kind(), (kwk::as<K>()));
  TTS_EQUAL(t->size(), kwk::config::size_type {4});

  auto tx = kwk::get<0>(t);
  auto ty = kwk::get<1>(t);
  for(std::size_t k = 0; k < 4; ++k)
  {
    TTS_EQUAL(tx[ k ], kumi::get<0>(src[ k ]));
    TTS_EQUAL(ty[ k ], kumi::get<1>(src[ k ]));
  }

  // Independent of the base : moving the base's fiber does not move the copy (and the
  // original records were never aliased by the base's owning storage).
  auto bx = kwk::get<0>(sa);
  bx[ 0 ] = 99.f;
  TTS_EQUAL(tx[ 0 ], 1.f);
  TTS_EQUAL(bx[ 0 ], 99.f);
  TTS_EQUAL(kumi::get<0>(src[ 0 ]), 1.f);
};

TTS_CASE("Managed table : a table over a function-backed base fills its fresh region")
{
  using namespace kwk::literals;

  constexpr auto flat = [](auto n) { return static_cast<int>(n); };

  auto           gen  = kwk::generator(flat, kwk::shape {4_c});

  auto           t    = kwk::table(kwk::source = gen);
  TTS_EQUAL(t->size(), kwk::config::size_type {4});
  for(std::size_t k = 0; k < 4; ++k) TTS_EQUAL(t[ k ], static_cast<int>(k));
  TTS_EXPECT_COMPILES(t, { t->storage(); });
  TTS_EXPECT_NOT_COMPILES(t, { t->generator(); });

  // The view over the same function-backed source stays function-backed (it borrows the callable,
  // it owns no storage) : the matrix's two routes, one per factory.
  auto v = kwk::view(kwk::source = gen);
  TTS_EQUAL(v[ 0 ], 0);
  TTS_EQUAL(v[ 3 ], 3);
  TTS_EXPECT_NOT_COMPILES(v, { v->storage(); });
  TTS_TYPE_IS(decltype(v->generator()), std::remove_const_t<decltype(flat)>);
};

TTS_CASE("Managed table : a based pipeline fills flat (the base rides at the read)")
{
  using namespace kwk::literals;
  using K            = kumi::tuple<int, double>;

  std::vector<K> src = {
      {0, 10.},
      {1, 11.},
      {2, 12.},
      {3, 13.}
  };

  // A based (fortran) base: the table over it fills FLAT, the base applies at the read.
  auto base = kwk::table(kwk::source = src, kwk::fortran_index);
  auto t    = kwk::table(kwk::source = base);
  TTS_EQUAL(t->kind(), (kwk::as<K>()));
  TTS_EQUAL(t->size(), kwk::config::size_type {4});

  auto ti = kwk::get<0>(t);
  auto td = kwk::get<1>(t);
  // The fill is flat : every slot, including the last (the one a based position copy misses).
  TTS_EQUAL(ti[ 1 ], kumi::get<0>(src[ 0 ])); // fortran : logical 1 is physical 0
  TTS_EQUAL(ti[ 4 ], kumi::get<0>(src[ 3 ]));
  TTS_EQUAL(td[ 1 ], kumi::get<1>(src[ 0 ]));
  TTS_EQUAL(td[ 4 ], kumi::get<1>(src[ 3 ]));

  // Independent of the base : the copy is a copy.
  auto bi = kwk::get<0>(base);
  bi[ 1 ] = 99;
  TTS_EQUAL(ti[ 1 ], kumi::get<0>(src[ 0 ]));
  TTS_EQUAL(bi[ 1 ], 99);

  // The same for a function-backed base : the callable is read at its flat index (the base
  // applies at the read, after the fill) — the last slot is the one a based copy misses.
  constexpr auto ramp = [](auto n) { return static_cast<int>(n) * 10; };
  auto           gen  = kwk::generator(ramp, kwk::shape {4_c}, kwk::fortran_index);
  auto           g    = kwk::table(kwk::source = gen);
  TTS_EQUAL(g[ 1 ], 0);  // logical 1 -> physical 0 -> ramp(0)
  TTS_EQUAL(g[ 4 ], 30); // logical 4 -> physical 3 -> ramp(3)
};

TTS_CASE("Managed table : a based origin populates its own domain (the walk shifts by the origin)")
{
  using namespace kwk::literals;

  // The position domain starts at the origin : the fill addresses the 0-based walk (element k
  // in slot stride·k), the read resolves p to slot (p - origin)·stride.
  std::vector<int> src = {10, 20, 30, 40};
  auto             t   = kwk::table(
      kwk::source = src, kwk::of_stride = kwk::stride {2_c}, kwk::base_index = kumi::index<2>);
  TTS_EQUAL(t[ 2 ], 10);
  TTS_EQUAL(t[ 3 ], 20);
  TTS_EQUAL(t[ 4 ], 30);
  TTS_EQUAL(t[ 5 ], 40);

  // A canonical based table over a non-trivially-copyable kind : the flat fill starts every
  // slot's lifetime, the read resolves p to slot p - origin.
  std::vector<std::string> sv = {"a", "b", "c", "d"};
  auto                     s  = kwk::table(kwk::source = sv, kwk::base_index = kumi::index<2>);
  TTS_EQUAL((s[ 2 ]), (std::string {"a"}));
  TTS_EQUAL((s[ 3 ]), (std::string {"b"}));
  TTS_EQUAL((s[ 4 ]), (std::string {"c"}));
  TTS_EQUAL((s[ 5 ]), (std::string {"d"}));
};

TTS_CASE("Managed view : a tiled base rides its nested shape")
{
  using namespace kwk::literals;

  float ref[ 12 ] = {0.f, 1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f, 8.f, 9.f, 10.f, 11.f};
  auto  base      = kwk::table(kwk::source = ref,
                               kwk::shape {
                                   3_c, kwk::shape {2_c, 2_c}
  });

  auto  v         = kwk::view(kwk::source = base);
  TTS_EQUAL(v->size(), kwk::config::size_type {12});
  for(std::size_t i = 0; i < 3; ++i)
    for(std::size_t ti = 0; ti < 2; ++ti)
      for(std::size_t tj = 0; tj < 2; ++tj) TTS_EQUAL((v[ i, ti, tj ]), ref[ i * 4 + ti * 2 + tj ]);

  // A reshape WITH an explicit of_stride is a free embedding, not a re-interpretation : the
  // stride names its own walk (a flat unit stride over the contiguous region), the region fit
  // bounds it — allowed over a blocked base.
  auto flat = kwk::view(
      kwk::source = base, kwk::of_shape = kwk::shape {12_c}, kwk::of_stride = kwk::stride {1_c});
  TTS_EQUAL(flat[ 11 ], ref[ 11 ]);
};

TTS_CASE("Managed view : the source's own kind and order are accepted")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  coll     = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});

  // Equality is the acceptance : the source's own kind and order are carried, not refused.
  auto  same     = kwk::view(kwk::source = coll, kwk::as<float>());
  TTS_EQUAL((same[ 1, 2 ]), 6.f);
  auto same_order =
      kwk::table(kwk::source = coll, kwk::as<float>(), kwk::storage_order = kwk::order::row_major);
  TTS_EQUAL((same_order[ 1, 2 ]), 6.f);
  // An explicit allocator over a collection source selects the owning region's backend : the
  // table copies the source's bytes into the region the allocator names.
  auto alloc = kwk::table(kwk::source = coll, kwk::allocator = kwk::heap_allocator {});
  TTS_EQUAL((alloc[ 1, 2 ]), 6.f);
  // The offset re-bases over a non-parametric base : the view borrows the collection's region
  // from the anchored element onward, a reduced shape fitting it.
  auto re = kwk::view(kwk::source = coll, kwk::offset = 1, kwk::shape {1_c, 3_c});
  TTS_EQUAL((re[ 0, 0 ]), 2.f);
  TTS_EQUAL((re[ 0, 2 ]), 4.f);
  // A function-backed source is a source too : the view borrows the callable (it owns no
  // addressable storage, so it stays function-backed) and reads through it.
  auto gen = kwk::generator([](auto n) { return static_cast<int>(n); }, kwk::shape {4_c});
  auto gv  = kwk::view(kwk::source = gen);
  TTS_EQUAL(gv[ 0 ], 0);
  TTS_EQUAL(gv[ 3 ], 3);
};

TTS_CASE("Managed view : a region that does not fit the base's is rejected")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  coll     = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});

  // Too large : 8 floats need 32 bytes, the base's region holds 24.
  TTS_THROW((kwk::view(kwk::source = coll, kwk::shape {8_c})), char const*);

  // A product keeps the base's record count (a smaller shape is not a fit either).
  using K            = kumi::tuple<float, double>;
  std::vector<K> src = {
      {1.f, 10.},
      {2.f, 20.},
      {3.f, 30.},
      {4.f, 40.}
  };
  auto sa = kwk::table(kwk::source = src, kwk::of_shape = kwk::shape {4_c});
  TTS_THROW((kwk::view(kwk::source = sa, kwk::shape {2_c})), char const*);
};

TTS_CASE("Managed view : a view over a collection carries the base's stored order")
{
  using namespace kwk::literals;

  float ref[ 4 ] = {1.f, 2.f, 3.f, 4.f};
  // The base stores the order it was folded at construction : no explicit order, so the
  // row-major default (the explicit stride {1,2} is a free embedding over it). A view over the
  // base carries that stored order (never re-derived), and addresses the region through the
  // base's own stride. The fill scatters the source's walk to the strided slots — slot i + 2j
  // holds the (i*2 + j)-th element — so the view's readout is the table's own walk-ordered
  // readout.
  auto  base =
      kwk::table(kwk::source = ref, kwk::shape {2_c, 2_c}, kwk::of_stride = kwk::stride {1_c, 2_c});
  TTS_EQUAL(base->order(), kwk::order::row_major);

  auto v = kwk::view(kwk::source = base);
  TTS_EQUAL(v->order(), kwk::order::row_major);
  for(std::size_t i = 0; i < 2; ++i)
    for(std::size_t j = 0; j < 2; ++j) TTS_EQUAL((v[ i, j ]), ref[ 2 * i + j ]);
};

TTS_CASE("Managed view : a dynamic-shape product base stores its order (a view carries it)")
{
  using namespace kwk;
  using namespace kwk::literals;
  using K = kumi::tuple<int, int>;

  // A dynamic shape has no static (shape, stride) pair to re-derive : the explicit order is
  // stored with the bag, and a view carries that stored order (its canonical stride).
  {
    std::vector<K> src = {
        {1, 10},
        {2, 20},
        {3, 30},
        {4, 40}
    };
    int  m = 2, n = 2;
    auto base = kwk::table(
        kwk::source        = src,
        kwk::of_shape      = kwk::shape {static_cast<std::size_t>(m), static_cast<std::size_t>(n)},
        kwk::storage_order = kwk::order::aos);
    auto v = kwk::view(kwk::source = base);
    for(int i = 0; i < 2; ++i)
      for(int j = 0; j < 2; ++j)
      {
        auto e = v[ i, j ];
        // Column-major : slot j * 2 + i.
        TTS_EQUAL((kumi::get<0>(e)), (2 * j + i + 1));
        TTS_EQUAL((kumi::get<1>(e)), (2 * j + i + 1) * 10);
      }
  }

  // The row-major dynamic base stores the row-major descriptor (a degenerate 1-D pair keeps it
  // too : the row- and column-derived stride types coincide).
  {
    std::vector<K> src = {
        {1, 10},
        {2, 20},
        {3, 30},
        {4, 40}
    };
    int  m = 2, n = 2;
    auto base = kwk::table(
        kwk::source        = src,
        kwk::of_shape      = kwk::shape {static_cast<std::size_t>(m), static_cast<std::size_t>(n)},
        kwk::storage_order = kwk::order::soa);
    auto v = kwk::view(kwk::source = base);
    for(int i = 0; i < 2; ++i)
      for(int j = 0; j < 2; ++j)
      {
        auto e = v[ i, j ];
        // Row-major : slot i * 2 + j.
        TTS_EQUAL((kumi::get<0>(e)), (2 * i + j + 1));
        TTS_EQUAL((kumi::get<1>(e)), (2 * i + j + 1) * 10);
      }
  }
};

TTS_CASE("Managed view : the stored order is the explicit order when one is named")
{
  using namespace kwk::literals;

  float ref[ 4 ] = {1.f, 2.f, 3.f, 4.f};
  // An explicit order is folded at construction and stored : `->order()` reports it (the stride
  // is its canonical one), and a view over the base carries it verbatim.
  auto  base     = kwk::table(
      kwk::source = ref, kwk::shape {2_c, 2_c}, kwk::storage_order = kwk::order::column_major);
  TTS_EQUAL(base->order(), kwk::order::column_major);

  auto v = kwk::view(kwk::source = base);
  TTS_EQUAL(v->order(), kwk::order::column_major);
  // The view addresses the region through the base's canonical column-major stride : the flat
  // fill put element k in slot k, and (i, j) resolves to slot i + 2j.
  for(std::size_t i = 0; i < 2; ++i)
    for(std::size_t j = 0; j < 2; ++j) TTS_EQUAL((v[ i, j ]), ref[ i + 2 * j ]);
};

TTS_CASE("Managed view : a gapped-stride base is a valid table, and a view borrows its stride")
{
  using namespace kwk::literals;

  // A stride that is canonical for NO order (row-major {3,1}, column-major {1,2} over {2,3})
  // is a gapped free embedding (cosize 8 over 6 positions) : the owning table sizes its region
  // by the cosize and scatters each source element to its position's strided slot, so it
  // builds. A view over the base is equally valid — the base's facts (shape, gapped stride,
  // pipeline) ride verbatim — while the table is still refused (it needs a canonical source).
  float ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  base =
      kwk::table(kwk::source = ref, kwk::shape {2_c, 3_c}, kwk::of_stride = kwk::stride {3_c, 2_c});
  TTS_EQUAL(base->stride(), (kwk::stride {3_c, 2_c}));
  // The fill scatters the source's row-major sequence to the strided slots : position (i, j)
  // reads back the (i*3 + j)-th element.
  TTS_EQUAL((base[ 0, 0 ]), 1.f);
  TTS_EQUAL((base[ 0, 1 ]), 2.f);
  TTS_EQUAL((base[ 0, 2 ]), 3.f);
  TTS_EQUAL((base[ 1, 0 ]), 4.f);
  TTS_EQUAL((base[ 1, 1 ]), 5.f);
  TTS_EQUAL((base[ 1, 2 ]), 6.f);
  // The view borrows the base's region and layout verbatim : the gapped stride stands, and
  // position (i, j) reads the base's own strided slot.
  auto sub = kwk::view(kwk::source = base);
  TTS_EQUAL(sub->stride(), (kwk::stride {3_c, 2_c}));
  TTS_EQUAL((sub[ 0, 0 ]), 1.f);
  TTS_EQUAL((sub[ 0, 1 ]), 2.f);
  TTS_EQUAL((sub[ 0, 2 ]), 3.f);
  TTS_EQUAL((sub[ 1, 0 ]), 4.f);
  TTS_EQUAL((sub[ 1, 1 ]), 5.f);
  TTS_EQUAL((sub[ 1, 2 ]), 6.f);
  // The table is still refused : it needs a canonical source.
  TTS_THROW((kwk::table(kwk::source = base)), char const*);

  // A borrowed view's stride cosize overrunning the source's extent is rejected at runtime.
  auto coll = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});
  TTS_THROW((kwk::view(kwk::source = coll, kwk::of_stride = kwk::stride {3_c, 2_c})), char const*);
};

TTS_CASE("Managed view : a gapped free embedding over a collection borrows the strided span")
{
  using namespace kwk::literals;

  std::vector<int> src(12);
  for(std::size_t k = 0; k < src.size(); ++k) src[ k ] = static_cast<int>(k);
  auto coll = kwk::view(kwk::source = src, kwk::shape {3_c, 4_c});

  // A gapped stride {5,1} over the {2,3} window : the span is the cosize 5 + 2 + 1 = 8, which
  // fits the source's 12 elements, and the read at (i, j) resolves into source slot 5i + j.
  auto v    = kwk::view(kwk::source    = coll,
                        kwk::of_shape  = kwk::shape {2_c, 3_c},
                        kwk::of_stride = kwk::stride {5_c, 1_c});
  TTS_EQUAL((v[ 0, 0 ]), 0);
  TTS_EQUAL((v[ 0, 1 ]), 1);
  TTS_EQUAL((v[ 0, 2 ]), 2);
  TTS_EQUAL((v[ 1, 0 ]), 5);
  TTS_EQUAL((v[ 1, 1 ]), 6);
  TTS_EQUAL((v[ 1, 2 ]), 7);

  // The same stride over the source's FULL {3,4} shape spans the cosize 10 + 3 + 1 = 14 —
  // past the source's 12 elements — and is rejected.
  TTS_THROW((kwk::view(kwk::source    = coll,
                       kwk::of_shape  = kwk::shape {3_c, 4_c},
                       kwk::of_stride = kwk::stride {5_c, 1_c})),
            char const*);
};

TTS_CASE("Managed view : a re-based gapped embedding is bounded by the source's remainder")
{
  using namespace kwk::literals;

  std::vector<int> src(12);
  for(std::size_t k = 0; k < src.size(); ++k) src[ k ] = static_cast<int>(k);
  auto coll = kwk::view(kwk::source = src, kwk::shape {3_c, 4_c});

  // Anchored at element 2, the {2,3} window's span 8 fits the 10 remaining elements, and the
  // read at (i, j) resolves into source slot 2 + 5i + j.
  auto v    = kwk::view(kwk::source    = coll,
                        kwk::of_shape  = kwk::shape {2_c, 3_c},
                        kwk::of_stride = kwk::stride {5_c, 1_c},
                        kwk::offset    = 2);
  TTS_EQUAL((v[ 0, 0 ]), 2);
  TTS_EQUAL((v[ 0, 1 ]), 3);
  TTS_EQUAL((v[ 0, 2 ]), 4);
  TTS_EQUAL((v[ 1, 0 ]), 7);
  TTS_EQUAL((v[ 1, 1 ]), 8);
  TTS_EQUAL((v[ 1, 2 ]), 9);

  // Anchored at element 5, only 7 elements remain — the span 8 overruns the remainder.
  TTS_THROW((kwk::view(kwk::source    = coll,
                       kwk::of_shape  = kwk::shape {2_c, 3_c},
                       kwk::of_stride = kwk::stride {5_c, 1_c},
                       kwk::offset    = 5)),
            char const*);
};

TTS_CASE("Managed view : a table over a collection fills a gapped embedding value-correct")
{
  using namespace kwk::literals;

  std::vector<int> src(6);
  for(std::size_t k = 0; k < src.size(); ++k) src[ k ] = static_cast<int>(k + 1);
  auto coll = kwk::view(kwk::source = src, kwk::shape {2_c, 3_c});

  // Gapped stride {4,1} : owns the cosize-7 region, fills one source record per position.
  auto t    = kwk::table(kwk::source = coll, kwk::of_stride = kwk::stride {4_c, 1_c});
  TTS_EQUAL(t->stride(), (kwk::stride {4_c, 1_c}));
  TTS_EQUAL((t[ 0, 0 ]), 1);
  TTS_EQUAL((t[ 0, 1 ]), 2);
  TTS_EQUAL((t[ 0, 2 ]), 3);
  TTS_EQUAL((t[ 1, 0 ]), 4);
  TTS_EQUAL((t[ 1, 1 ]), 5);
  TTS_EQUAL((t[ 1, 2 ]), 6);
};

TTS_CASE("Managed view : a gapped generator table reads the callable at its strided slot")
{
  using namespace kwk::literals;

  // The gap (slot 3) holds the default-init: no position resolves it.
  constexpr auto ramp = [](auto n) { return static_cast<int>(n) * 10; };
  auto           gen  = kwk::generator(ramp, kwk::shape {2_c, 3_c});
  auto           t    = kwk::table(kwk::source = gen, kwk::of_stride = kwk::stride {4_c, 1_c});
  TTS_EQUAL(t->stride(), (kwk::stride {4_c, 1_c}));
  TTS_EQUAL((t[ 0, 0 ]), 0);
  TTS_EQUAL((t[ 0, 1 ]), 10);
  TTS_EQUAL((t[ 0, 2 ]), 20);
  TTS_EQUAL((t[ 1, 0 ]), 40);
  TTS_EQUAL((t[ 1, 1 ]), 50);
  TTS_EQUAL((t[ 1, 2 ]), 60);
};

TTS_CASE("Managed view : a re-based region that overruns the source is rejected")
{
  using namespace kwk::literals;

  float ref[ 4 ] = {1.f, 2.f, 3.f, 4.f};
  auto  base     = kwk::view(kwk::source = ref, kwk::shape {4_c});

  // A re-base (an `offset`) anchors the sub-view at element `off` and keeps the merged shape's
  // element count : the element range [off, off + shp.size()) must lie within the source's
  // [0, source_count). Anchoring at element 1 over the source's full 4-element shape needs 5
  // elements but only 3 remain — an element-count fit failure, thrown at runtime (the offset is
  // a value, so it is decided here even over fully static geometry ; the full-region fit is a
  // separate check against the source's whole region, not the re-based remainder).
  TTS_THROW((kwk::view(kwk::source = base, kwk::offset = 1)), char const*);

  // The offset itself running past the last element is the earlier, distinct rejection.
  TTS_THROW((kwk::view(kwk::source = base, kwk::offset = 5)), char const*);

  // The exact-fit boundary : anchoring at element 1 over a 3-element shape reads the tail
  // [1, 4) of the source and is accepted.
  auto tail = kwk::view(kwk::source = base, kwk::of_shape = kwk::shape {3_c}, kwk::offset = 1);
  TTS_EQUAL(tail->size(), kwk::config::size_type {3});
  TTS_EQUAL(tail[ 0 ], 2.f);
  TTS_EQUAL(tail[ 2 ], 4.f);
};

TTS_CASE("Managed view : a re-based slice stride that overruns the source is rejected")
{
  using namespace kwk::literals;

  float ref[ 8 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f, 8.f};
  auto  base     = kwk::view(kwk::source = ref, kwk::shape {2_c, 4_c}); // 8 elements (0..7)

  // A re-based sub-view's span is the stride's cosize over the merged shape, not shp.size().
  TTS_THROW((kwk::view(kwk::source    = base,
                       kwk::of_shape  = kwk::shape {2_c, 2_c},
                       kwk::of_stride = kwk::stride {1_c, 4_c},
                       kwk::offset    = 3)),
            char const*);

  // The same stride anchored at element 2 spans exactly the 6 remaining elements (8 - 2) : the
  // slice reads flat {2, 6, 3, 7} (dot {i, j} x {1, 4} + 2) and is accepted.
  auto v = kwk::view(kwk::source    = base,
                     kwk::of_shape  = kwk::shape {2_c, 2_c},
                     kwk::of_stride = kwk::stride {1_c, 4_c},
                     kwk::offset    = 2);
  TTS_EQUAL((v[ 0, 0 ]), 3.f);
  TTS_EQUAL((v[ 0, 1 ]), 7.f);
  TTS_EQUAL((v[ 1, 0 ]), 4.f);
  TTS_EQUAL((v[ 1, 1 ]), 8.f);
};

TTS_CASE("Managed view : a re-based view over a blocked product source is rejected")
{
  using namespace kwk::literals;
  using K = kumi::tuple<double, double>;

  std::vector<K> src;
  for(int r = 0; r < 8; ++r)
    src.push_back(K {static_cast<double>(r), 10. * static_cast<double>(r)});

  // A 2 x 4 product table laid out AoSoA : the per-leaf byte address is not a linear function of
  // the flat record index (the field run is grouped over the innermost axis, block length 4).
  auto base = kwk::table(kwk::source        = src,
                         kwk::of_shape      = kwk::shape {2_c, 4_c},
                         kwk::storage_order = kwk::order::aosoa);

  // The elements 1 to 4 : the axes of 2 x 2 run from the first block of 4 to the second.
  TTS_THROW((kwk::view(kwk::source = base, kwk::of_shape = kwk::shape {2_c, 2_c}, kwk::offset = 1)),
            char const*);

  // The same elements as one row.
  TTS_THROW((kwk::view(kwk::source = base, kwk::of_shape = kwk::shape {1_c, 4_c}, kwk::offset = 1)),
            char const*);

  // The block-aligned re-tile that keeps the source's block structure (a whole row — one AoSoA
  // block of 4 — anchored on a block boundary) composes and reads the correct records.
  auto row = kwk::view(kwk::source = base, kwk::of_shape = kwk::shape {1_c, 4_c}, kwk::offset = 4);
  auto rx  = kwk::get<0>(row);
  auto ry  = kwk::get<1>(row);
  for(std::size_t j = 0; j < 4; ++j)
  {
    TTS_EQUAL((rx[ 0, j ]), kumi::get<0>(src[ 4 + j ]));
    TTS_EQUAL((ry[ 0, j ]), kumi::get<1>(src[ 4 + j ]));
  }
};

TTS_CASE("Managed table : a re-based (offset) table over a product collection fills the sub-region")
{
  using namespace kwk::literals;
  using K = kumi::tuple<double, double>;

  std::vector<K> src;
  for(int r = 0; r < 8; ++r)
    src.push_back(K {static_cast<double>(r), 10. * static_cast<double>(r)});

  // AoSoA: the per-leaf byte address is not a flat record index.
  auto base = kwk::table(kwk::source        = src,
                         kwk::of_shape      = kwk::shape {2_c, 4_c},
                         kwk::storage_order = kwk::order::aosoa);

  // Re-tile the source to 2 x 2 and anchor at record 1 : the table owns a fresh region filled from
  // the source's records [1, 5) — logical (i, j) is source record 1 + 2 * i + j.
  auto t = kwk::table(kwk::source = base, kwk::of_shape = kwk::shape {2_c, 2_c}, kwk::offset = 1);
  TTS_EQUAL(t->size(), kwk::config::size_type {4});

  auto tx = kwk::get<0>(t);
  auto ty = kwk::get<1>(t);
  for(std::size_t i = 0; i < 2; ++i)
    for(std::size_t j = 0; j < 2; ++j)
    {
      std::size_t const r = 1 + 2 * i + j;
      TTS_EQUAL((tx[ i, j ]), kumi::get<0>(src[ r ]));
      TTS_EQUAL((ty[ i, j ]), kumi::get<1>(src[ r ]));
    }
};

TTS_CASE("Managed view : a table over a column-major collection copies its region")
{
  using namespace kwk::literals;

  float ref[ 4 ] = {0.f, 1.f, 2.f, 3.f};
  // Column-major : element (i, j) in slot i + 2 * j. A table over the collection copies the
  // region byte for byte — the canonical check reads the stored column-major order.
  auto  base     = kwk::table(kwk::source        = ref,
                              kwk::of_shape      = kwk::shape {2_c, 2_c},
                              kwk::storage_order = kwk::order::column_major);
  auto  t        = kwk::table(kwk::source = base);
  for(std::size_t i = 0; i < 2; ++i)
    for(std::size_t j = 0; j < 2; ++j) TTS_EQUAL((t[ i, j ]), ref[ i + 2 * j ]);
};

TTS_CASE("Managed view : a table over a custom-order collection reads its stored order")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {0.f, 1.f, 2.f, 3.f, 4.f, 5.f};
  // A custom order (the (2, 3) transpose : element (i, j) in slot i + 2 * j) : the canonical
  // check reads the stored order's own descriptor, not a preset constant.
  auto  base     = kwk::table(
      kwk::source        = ref,
      kwk::of_shape      = kwk::shape {2_c, 3_c},
      kwk::storage_order = [](int i, int) { return 1 - i; });
  auto t = kwk::table(kwk::source = base);
  for(std::size_t i = 0; i < 2; ++i)
    for(std::size_t j = 0; j < 3; ++j) TTS_EQUAL((t[ i, j ]), ref[ i + 2 * j ]);
};

TTS_CASE("Managed view : a field view over a blocked (AoSoA) parent is a scalar sub-view")
{
  using namespace kwk::literals;
  using K = kumi::tuple<double, double>;

  std::vector<K> src;
  for(int r = 0; r < 8; ++r)
    src.push_back(K {static_cast<double>(r), 10. * static_cast<double>(r)});

  // AoSoA, block length W = 4 : the field view is a bare scalar tensor over the projected stride,
  // so it reads the x values and every sub-view composes as a plain scalar window.
  auto base = kwk::table(kwk::source        = src,
                         kwk::of_shape      = kwk::shape {2_c, 4_c},
                         kwk::storage_order = kwk::order::aosoa);
  auto f1   = kwk::get<0>(base);
  TTS_TYPE_IS(std::remove_cvref_t<decltype(f1)>::value_type, double);
  // The projected stride values : the parent's record stride {4, 1} read in the leaf's units —
  // the block footprint (W = 4 blocks × 2 leaves = 8) paces the record axis, the leaf walks the
  // block.
  TTS_EQUAL(base->stride(), (kwk::stride {4_c, 1_c}));
  TTS_EQUAL(f1->stride(), (kwk::stride {8_c, 1_c}));

  // The full field view reads the x values through its own projected stride.
  for(std::size_t i = 0; i < 2; ++i)
    for(std::size_t j = 0; j < 4; ++j) TTS_EQUAL((f1[ i, j ]), static_cast<double>(i * 4 + j));
  TTS_EQUAL((f1[ 1, 3 ]), 7.);

  // A STATIC window is a plain scalar sub-view : a whole row composes and reads that row's values.
  auto row0 = f1[ 0 ];
  auto row1 = f1[ 1 ];
  TTS_EQUAL(row0->shape(), (kwk::shape {4_c}));
  for(std::size_t j = 0; j < 4; ++j)
  {
    TTS_EQUAL((row0[ j ]), static_cast<double>(j));
    TTS_EQUAL((row1[ j ]), 4. + static_cast<double>(j));
  }

  // A field view is a bare scalar tensor : every slicer window over it composes as a valid
  // scalar sub-view (full row, half row, mid-block half row).
  auto win = f1[ kwk::slicer {1, 2, 1}, kwk::slicer {0, 4, 1} ];
  for(std::size_t j = 0; j < 4; ++j) TTS_EQUAL((win[ 0, j ]), 4. + static_cast<double>(j));
  auto fwin = f1[ kwk::slicer {0, 1, 1}, kwk::slicer {0, 2, 1} ];
  TTS_EQUAL((fwin[ 0, 0 ]), 0.);
  TTS_EQUAL((fwin[ 0, 1 ]), 1.);
  auto mid = f1[ kwk::slicer {0, 1, 1}, kwk::slicer {1, 3, 1} ];
  TTS_EQUAL((mid[ 0, 0 ]), 1.);
  TTS_EQUAL((mid[ 0, 1 ]), 2.);

  // Slicer windows compose as scalar sub-views : the offset is dotted against the field view's
  // own projected stride and the sub-stride rides along, so the walk stays inside the window —
  // even across the source's block boundary (the field view has no blocks of its own).
  auto sq = f1[ kwk::slicer {0, 2, 1}, kwk::slicer {0, 2, 1} ];
  TTS_EQUAL((sq[ 0, 0 ]), 0.);
  TTS_EQUAL((sq[ 0, 1 ]), 1.);
  TTS_EQUAL((sq[ 1, 0 ]), 4.);
  TTS_EQUAL((sq[ 1, 1 ]), 5.);
  auto msq = f1[ kwk::slicer {0, 2, 1}, kwk::slicer {1, 3, 1} ];
  TTS_EQUAL((msq[ 0, 0 ]), 1.);
  TTS_EQUAL((msq[ 0, 1 ]), 2.);
  TTS_EQUAL((msq[ 1, 0 ]), 5.);
  TTS_EQUAL((msq[ 1, 1 ]), 6.);
  // A RAW re-base (no of_stride) is refused : the projected stride gaps the x rows with the
  // sibling field's bytes, so the re-shape's canonical re-interpretation would cross the gaps.
  TTS_THROW((kwk::builder(kwk::options {
                kwk::source = f1, kwk::of_shape = kwk::shape {2_c, 2_c},
                      kwk::offset = 0
  })),
            char const*);
  // and an interior anchor (offset 1, same walk) would step on the sibling field's bytes.
  TTS_THROW((kwk::builder(kwk::options {
                kwk::source = f1, kwk::of_shape = kwk::shape {1_c, 4_c},
                      kwk::offset = 1
  })),
            char const*);

  // A slice of the PRODUCT base keeps the blocks of the base : it reads across their boundary.
  auto bsq = base[ kwk::slicer {0, 2, 1}, kwk::slicer {1, 3, 1} ];
  for(std::size_t i = 0; i < 2; ++i)
    for(std::size_t j = 0; j < 2; ++j) TTS_EQUAL((bsq[ i, j ]), src[ i * 4 + j + 1 ]);
};

//==================================================================================================
// Property surface : every component rides into the managed view at the type level, and the
// derived facts are the base's own.
//==================================================================================================
TTS_CASE("Managed view : the property surface of a canonical base rides as the base's")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  coll     = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});
  auto  v        = kwk::view(kwk::source = coll);

  // The folded storage order is carried (the pack's last member) and rides as the base's, and
  // the whole component pack is the base's own.
  TTS_TYPE_IS((std::remove_cvref_t<decltype(v->order())>),
              (std::remove_cvref_t<decltype(coll->order())>));
  TTS_TYPE_IS((std::remove_cvref_t<decltype(v->shape())>),
              (std::remove_cvref_t<decltype(coll->shape())>));
  TTS_TYPE_IS((std::remove_cvref_t<decltype(v->stride())>),
              (std::remove_cvref_t<decltype(coll->stride())>));
  TTS_TYPE_IS((std::remove_cvref_t<decltype(v->layout())>),
              (std::remove_cvref_t<decltype(coll->layout())>));
  TTS_TYPE_IS((std::remove_cvref_t<decltype(v->kind())>),
              (std::remove_cvref_t<decltype(coll->kind())>));
  TTS_TYPE_IS((std::remove_cvref_t<decltype(v->axes())>),
              (std::remove_cvref_t<decltype(coll->axes())>));
  TTS_TYPE_IS((std::remove_cvref_t<decltype(v->accessor())>),
              (std::remove_cvref_t<decltype(coll->accessor())>));
  TTS_TYPE_IS((std::remove_cvref_t<decltype(v->topology())>),
              (std::remove_cvref_t<decltype(coll->topology())>));

  // The derived facts ride : the static type-level members and the layout-derived counts.
  TTS_CONSTEXPR_EQUAL(decltype(v)::ndim, decltype(coll)::ndim);
  TTS_CONSTEXPR_EQUAL(decltype(v)::itemsize, decltype(coll)::itemsize);
  TTS_CONSTEXPR_EQUAL(decltype(v)::itemsize, kwk::config::size_type {4});
  TTS_EQUAL(v->size(), coll->size());
  TTS_EQUAL(v->cosize(), coll->cosize());

  // The index generator of each dimension is the base's.
  std::vector<std::ptrdiff_t> bias, biv;
  for(auto i: coll->indexes(0)) bias.push_back(i);
  for(auto i: v->indexes(0)) biv.push_back(i);
  TTS_EQUAL(bias.size(), biv.size());
  for(std::size_t k = 0; k < bias.size() && k < biv.size(); ++k) TTS_EQUAL(biv[ k ], bias[ k ]);
};

//==================================================================================================
// A view over a collection borrows : the managed view's storage is the base's blob, same object,
// same data pointer. The region is one and the same.
//==================================================================================================
TTS_CASE("Managed view : the borrowed region is the base's own storage")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  coll     = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});
  auto  v        = kwk::view(kwk::source = coll);

  // Same storage type, same blob object, same bytes.
  TTS_TYPE_IS(std::remove_cvref_t<decltype(v->storage())>,
              std::remove_cvref_t<decltype(coll->storage())>);
  TTS_EQUAL(v->storage().data(), coll->storage().data());
  TTS_EQUAL(v->storage().data(), static_cast<void*>(ref));
};

//==================================================================================================
// A re-shape keeps the base's kind and re-derives the stride and layout from the new shape : the
// property surface is rebuilt over the re-shaped geometry, never patched.
//==================================================================================================
TTS_CASE("Managed view : a re-shape re-derives the canonical stride and layout")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  coll     = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});
  auto  rs       = kwk::view(kwk::source = coll, kwk::shape {3_c, 2_c});

  // The kind and topology are the base's ; the shape is the user's, and the stride/layout are
  // the canonical row-major ones of that shape ({2,1} over {3,2}).
  TTS_TYPE_IS((std::remove_cvref_t<decltype(rs->kind())>),
              (std::remove_cvref_t<decltype(coll->kind())>));
  TTS_TYPE_IS((std::remove_cvref_t<decltype(rs->topology())>),
              (std::remove_cvref_t<decltype(coll->topology())>));
  TTS_EQUAL(rs->shape(), (kwk::shape {3_c, 2_c}));
  TTS_EQUAL(rs->stride(), (kwk::stride {2_c, 1_c}));
  TTS_EQUAL(rs->layout().size(), kwk::config::size_type {6});

  // The re-shaped region is the same bytes the base borrows.
  TTS_EQUAL(rs->storage().data(), static_cast<void*>(ref));
};

//==================================================================================================
// A static slice of a base is itself a managed base : its reduced, canonical surface (shape of
// the slice, canonical stride of that shape) rides into a further view.
//==================================================================================================
TTS_CASE("Managed view : a static slice of a base is itself a managed base")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  coll     = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});
  auto  sl       = coll[ 0 ];
  auto  v        = kwk::view(kwk::source = sl);

  // The slice is a collection too : it still exposes the region it borrows, and the interior
  // view keeps borrowing it.
  TTS_EQUAL(sl->shape(), (kwk::shape {3_c}));
  TTS_EQUAL(sl->storage().data(), coll->storage().data());
  TTS_EQUAL(v->storage().data(), sl->storage().data());

  // The managed view rides the slice's surface : shape 3, the slice's canonical stride {1}, and
  // the slice's values.
  TTS_EQUAL(v->shape(), (kwk::shape {3_c}));
  TTS_EQUAL(v->stride(), (kwk::stride {1_c}));
  TTS_EQUAL(v->size(), kwk::config::size_type {3});
  for(std::size_t j = 0; j < 3; ++j) TTS_EQUAL(v[ j ], ref[ j ]);
};

//==================================================================================================
// A table over a slice owns a fresh region filled from the slice : the slice borrows the base's
// bytes, the table does not — it is an independent, value-correct copy.
//==================================================================================================
TTS_CASE("Managed table : a table over a slice owns a fresh region filled from the slice")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  coll     = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});
  auto  sl       = coll[ 0 ];
  auto  t        = kwk::table(kwk::source = sl);

  // The table owns a 12-byte inline stack region (3 floats), distinct from the slice's borrow.
  TTS_TYPE_IS(std::remove_cvref_t<decltype(t->storage())>,
              (kwk::blob<kwk::stack_allocator<12, 4>>));
  TTS_EXPECT(t->storage().data() != sl->storage().data());

  // Filled from the slice, value-correct.
  TTS_EQUAL(t->size(), kwk::config::size_type {3});
  for(std::size_t j = 0; j < 3; ++j) TTS_EQUAL(t[ j ], ref[ j ]);

  // Independent of the slice (and therefore of the base) : a write does not move the borrow.
  t[ 0 ] = 42.f;
  TTS_EQUAL(sl[ 0 ], 1.f);
  TTS_EQUAL(ref[ 0 ], 1.f);
};

//==================================================================================================
// A table over a fully static, canonical base selects the owning inline stack backend : the
// region the table fills and owns is a type-level stack blob.
//==================================================================================================
TTS_CASE("Managed table : over a fully static base the owned region is the inline stack blob")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  coll     = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});
  auto  t        = kwk::table(kwk::source = coll);

  TTS_TYPE_IS(std::remove_cvref_t<decltype(t->storage())>,
              (kwk::blob<kwk::stack_allocator<24, 4>>));
  TTS_EXPECT(t->storage().data() != coll->storage().data());

  TTS_EQUAL(t->shape(), (kwk::shape {2_c, 3_c}));
  TTS_EQUAL(t->size(), kwk::config::size_type {6});
  for(std::size_t i = 0; i < 2; ++i)
    for(std::size_t j = 0; j < 3; ++j) TTS_EQUAL((t[ i, j ]), ref[ i * 3 + j ]);

  // Owning : a write to the table leaves the borrowed base untouched.
  t[ 1, 1 ] = 42.f;
  TTS_EQUAL((coll[ 1, 1 ]), 5.f);
};

//==================================================================================================
// Over a runtime base the owning backend is the heap blob : the region size is a value, decided
// at runtime, so the table owns a heap region it fills from the base.
//==================================================================================================
TTS_CASE("Managed table : over a runtime base the owned region is the heap blob")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  dcoll    = kwk::view(kwk::source = ref, kwk::shape {6});
  auto  t        = kwk::table(kwk::source = dcoll);

  TTS_TYPE_IS(std::remove_cvref_t<decltype(t->storage())>, (kwk::blob<kwk::heap_allocator>));
  TTS_EXPECT(t->storage().data() != dcoll->storage().data());

  TTS_EQUAL(t->size(), kwk::config::size_type {6});
  for(std::size_t j = 0; j < 6; ++j) TTS_EQUAL(t[ j ], ref[ j ]);
  t[ 0 ] = 42.f;
  TTS_EQUAL(dcoll[ 0 ], 1.f);
};

//==================================================================================================
// A product base rides its bundle topology and axes whole (the static facts are the base's).
//==================================================================================================
TTS_CASE("Managed view : a product base rides its bundle topology and axes facts")
{
  using namespace kwk::literals;
  using K            = kumi::tuple<float, double>;

  std::vector<K> src = {
      {1.f, 10.},
      {2.f, 20.},
      {3.f, 30.},
      {4.f, 40.}
  };
  auto sa = kwk::table(kwk::source = src); // auto-SoA over the record range
  auto pv = kwk::view(kwk::source = sa);

  TTS_TYPE_IS((std::remove_cvref_t<decltype(pv->topology())>),
              (std::remove_cvref_t<decltype(sa->topology())>));
  TTS_TYPE_IS((std::remove_cvref_t<decltype(pv->axes())>),
              (std::remove_cvref_t<decltype(sa->axes())>));
  TTS_CONSTEXPR_EQUAL(decltype(pv)::ndim, decltype(sa)::ndim);
  TTS_CONSTEXPR_EQUAL(decltype(pv)::itemsize, kwk::config::size_type {16});
  TTS_EQUAL(pv->size(), sa->size());
  TTS_EQUAL(pv->cosize(), sa->cosize());
};

//==================================================================================================
// An AoSoA base rides its blocked axes whole : reads go through the parent's blocked readout.
//==================================================================================================
TTS_CASE("Managed view : an AoSoA base rides its blocked axes whole")
{
  using namespace kwk::literals;
  using K = kumi::tuple<float, double>;

  std::vector<K> src;
  for(int r = 0; r < 8; ++r) src.push_back(K {static_cast<float>(r), 10. * r});

  auto aosoa = kwk::table(kwk::source        = src,
                          kwk::of_shape      = kwk::shape {2_c, 4_c},
                          kwk::storage_order = kwk::order::aosoa);
  auto av    = kwk::view(kwk::source = aosoa);

  TTS_TYPE_IS((std::remove_cvref_t<decltype(av->axes())>),
              (std::remove_cvref_t<decltype(aosoa->axes())>));
  TTS_EQUAL(av->size(), kwk::config::size_type {8});

  auto ax = kwk::get<0>(av);
  auto ay = kwk::get<1>(av);
  for(std::size_t i = 0; i < 2; ++i)
    for(std::size_t j = 0; j < 4; ++j)
    {
      TTS_EQUAL((ax[ i, j ]), static_cast<float>(i * 4 + j));
      TTS_EQUAL((ay[ i, j ]), 10. * static_cast<double>(i * 4 + j));
    }
};

//==================================================================================================
// A boundary base rides its whole accessor pipeline : nothing re-derives or drops the boundary.
//==================================================================================================
TTS_CASE("Managed view : a boundary base rides its accessor pipeline whole")
{
  using namespace kwk::literals;

  float ref[ 3 ] = {1.f, 2.f, 3.f};
  auto  base     = kwk::view(kwk::source = ref, kwk::shape {3_c}, kwk::wrap);
  auto  v        = kwk::view(kwk::source = base);

  TTS_TYPE_IS((std::remove_cvref_t<decltype(v->accessor())>),
              (std::remove_cvref_t<decltype(base->accessor())>));

  // Wrap folds positions onto [0, 3) periodically : -1 -> 2, 3 -> 0, -2 -> 1, 4 -> 1.
  TTS_EQUAL(v[ -1 ], 3.f);
  TTS_EQUAL(v[ 3 ], 1.f);
  TTS_EQUAL(v[ -2 ], 2.f);
  TTS_EQUAL(v[ 4 ], 2.f);
};

//==================================================================================================
// A managed view is itself a collection : chaining views over it keeps sharing the region, and a
// table over it owns an independent fill. The managed route is closed under the factories.
//==================================================================================================
TTS_CASE(
    "Managed view : a managed view is itself a managed base (chained sources share one region)")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  coll     = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});
  auto  v        = kwk::view(kwk::source = coll);
  auto  w        = kwk::view(kwk::source = v);

  TTS_TYPE_IS((std::remove_cvref_t<decltype(w->shape())>),
              (std::remove_cvref_t<decltype(coll->shape())>));
  TTS_EQUAL(w->size(), kwk::config::size_type {6});
  TTS_EQUAL(w->storage().data(), v->storage().data());
  TTS_EQUAL(w->storage().data(), coll->storage().data());

  for(std::size_t i = 0; i < 2; ++i)
    for(std::size_t j = 0; j < 3; ++j) TTS_EQUAL((w[ i, j ]), ref[ i * 3 + j ]);

  // A table over the chained view owns an independent region filled from the same bytes.
  auto t = kwk::table(kwk::source = w);
  TTS_EXPECT(t->storage().data() != coll->storage().data());
  TTS_EQUAL((t[ 1, 2 ]), 6.f);
};

TTS_CASE("Managed view : a view over a field view rides the field's facts (a table is refused)")
{
  using namespace kwk::literals;
  using K = kumi::tuple<double, double>;

  std::vector<K> src(4);
  for(std::size_t r = 0; r < 4; ++r)
    src[ r ] = K {static_cast<double>(r), 10. * static_cast<double>(r)};

  // A 2 x 2 product table laid out AoSoA (block length W = 2) : the field view keeps the
  // parent's blocked axes whole, so its base bag carries them verbatim (a leaf-only kind
  // cannot re-derive that geometry).
  auto base = kwk::table(kwk::source        = src,
                         kwk::of_shape      = kwk::shape {2_c, 2_c},
                         kwk::storage_order = kwk::order::aosoa);
  auto f0   = kwk::get<0>(base);

  // A view over the field view borrows its facts verbatim (the leaf kind, the shape, the
  // kept-parent readout) : position (i, j) reads the field's (i, j) cell.
  auto v    = kwk::view(kwk::source = f0);
  TTS_EQUAL((v[ 0, 0 ]), 0.);
  TTS_EQUAL((v[ 0, 1 ]), 1.);
  TTS_EQUAL((v[ 1, 0 ]), 2.);
  TTS_EQUAL((v[ 1, 1 ]), 3.);

  // A table over the field view is refused : it re-derives its own geometry, which the field
  // view's leaf-only kind cannot (the kept axes are the parent's).
  TTS_THROW((kwk::table(kwk::source = f0)), char const*);
};

TTS_CASE("Managed view : a view over a sliced sub-view re-reads the sub-region")
{
  using namespace kwk::literals;

  std::array<int, 12> src {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
  auto                coll = kwk::view(kwk::source = src, kwk::shape {3_c, 4_c});

  // A slicer sub-view re-anchors the parent's region (a rebase) : a view over it borrows the
  // sub-view's facts verbatim — the reduced shape, the (gapped) stride, the re-based pipeline —
  // and re-reads the sub-region.
  auto                sub  = coll[ kwk::slicer {0, 2, 1}, kwk::slicer {1, 3, 1} ];
  TTS_EQUAL(sub->shape(), (kwk::shape {2_c, 2_c}));
  auto v = kwk::view(kwk::source = sub);
  TTS_EQUAL((v[ 0, 0 ]), 1);
  TTS_EQUAL((v[ 0, 1 ]), 2);
  TTS_EQUAL((v[ 1, 0 ]), 5);
  TTS_EQUAL((v[ 1, 1 ]), 6);
};

TTS_CASE("Managed view : a re-shape over a padded source is rejected")
{
  using namespace kwk::literals;

  // The slots 4 to 6 are the padding of the first row.
  auto const check = [](auto kind)
  {
    auto const t = kwk::table(
        kwk::of_shape = kwk::shape {2_c, 4_c}, kwk::of_stride = kwk::stride {7_c, 1_c}, kind);
    TTS_THROW((kwk::view(kwk::source = t, kwk::of_shape = kwk::shape {8_c})), char const*);
    TTS_EQUAL((kwk::view(kwk::source = t)->size()), 8);
  };
  check(kwk::as<int>());
  check(kwk::as<kumi::tuple<int, double>>());
};

TTS_CASE("Managed view : an empty source has no element to read")
{
  auto const t = kwk::table(
      kwk::of_shape = kwk::shape {0, 5}, kwk::of_stride = kwk::stride {1, 1}, kwk::as<int>());
  TTS_EQUAL(t->cosize(), 0);
  TTS_THROW((kwk::view(
                kwk::source = t, kwk::of_shape = kwk::shape {4}, kwk::of_stride = kwk::stride {1})),
            char const*);
};

TTS_CASE("Managed view : an empty slice is a view without element")
{
  auto const check = [](auto kind)
  {
    auto t = kwk::table(kwk::of_shape = kwk::shape {2, 4}, kind);
    TTS_EQUAL((t[ kwk::slicer {0, 1, 1}, kwk::slicer {1, 1, 2} ]->size()), 0);
    TTS_EQUAL((t[ kwk::slicer {1, 1, 1}, kwk::slicer {0, 2, 1} ]->cosize()), 0);
  };
  check(kwk::as<int>());
  check(kwk::as<kumi::tuple<int, double>>());
};
