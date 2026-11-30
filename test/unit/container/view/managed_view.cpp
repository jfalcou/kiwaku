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
#include <functional>
#include <vector>

//==================================================================================================
// Managed views : a `kwk::view` / `kwk::table` over a collection derives its bag from the
// collection's own components (kind, the order recovered from the collection's stored layout,
// shape, and the whole accessor pipeline verbatim), the user's options overwrite them only where
// compatible, and the storage is borrowed (view) or filled (table). The pipeline is the unit of
// addressing replacement (a single stage is rejected); the incompatible kind / order / shape and
// the runtime residuals (a dynamic-shape canonicality / region fit, a non-canonical user stride)
// are rejected at the factory signature (SFINAE-soft) or throw.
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
  TTS_EQUAL(v->size(), 6u);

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

  // A single stage is not patchable over a collection : the pipeline is the unit of replacement,
  // so a bare boundary (or an explicit one) is rejected.
  TTS_EXPECT_NOT_COMPILES(base, { kwk::view(kwk::source = base, kwk::mirror); });
  TTS_EXPECT_NOT_COMPILES(base, { kwk::view(kwk::source = base, kwk::boundary = kwk::mirror); });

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
  TTS_EQUAL(v->size(), 5u);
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
  TTS_EQUAL(v->size(), 4u);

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
      kwk::source = src, kwk::of_shape = kwk::shape {4_c}, kwk::storage_order = kwk::aos_order);

  auto v = kwk::view(kwk::source = aos);
  TTS_TYPE_IS(std::remove_cvref_t<decltype(v)>::value_type, K);
  TTS_EQUAL(v->size(), 4u);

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
  TTS_EQUAL(t->size(), 4u);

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

  // A table over a function-backed collection OWNS its region and fills it from the callable —
  // the result is a memory-backed space (never a generator) : it has `->storage()`, no
  // `->generator()`, and reads the callable's values.
  auto           t    = kwk::table(kwk::source = gen);
  TTS_EQUAL(t->size(), 4u);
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

  // A product base carrying a based (fortran) pipeline : a position copy through it would resolve
  // the base's SHIFTED read — its image misses flat slots — so the table over it fills FLAT
  // (record k of the table is record k of the base) and the base applies at the read.
  auto base = kwk::table(kwk::source = src, kwk::fortran_index);
  auto t    = kwk::table(kwk::source = base);
  TTS_EQUAL(t->kind(), (kwk::as<K>()));
  TTS_EQUAL(t->size(), 4u);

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

TTS_CASE("Managed view : a tiled base rides its nested shape (a re-shape is rejected)")
{
  using namespace kwk::literals;

  float ref[ 12 ] = {0.f, 1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f, 8.f, 9.f, 10.f, 11.f};
  auto  base      = kwk::table(kwk::source = ref,
                               kwk::shape {
                                   3_c, kwk::shape {2_c, 2_c}
  });

  auto  v         = kwk::view(kwk::source = base);
  TTS_EQUAL(v->size(), 12u);
  for(std::size_t i = 0; i < 3; ++i)
    for(std::size_t ti = 0; ti < 2; ++ti)
      for(std::size_t tj = 0; tj < 2; ++tj) TTS_EQUAL((v[ i, ti, tj ]), ref[ i * 4 + ti * 2 + tj ]);

  // A re-shape needs a flat base (one contiguous, canonically-strided region).
  TTS_EXPECT_NOT_COMPILES(base, { kwk::view(kwk::source = base, kwk::shape {12_c}); });
};

TTS_CASE("Managed view : the frozen traversal is rejected")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  coll     = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});

  // The kind is the base's.
  TTS_EXPECT_NOT_COMPILES(coll, { kwk::view(kwk::source = coll, kwk::as<double>()); });
  // The storage order is the base's.
  TTS_EXPECT_NOT_COMPILES(
      coll, { kwk::view(kwk::source = coll, kwk::storage_order = kwk::column_major_order); });
  // The base origin is the base's : a single stage cannot be patched onto the base's pipeline.
  TTS_EXPECT_NOT_COMPILES(coll,
                          { kwk::view(kwk::source = coll, kwk::base_index = kumi::index<1>); });
  // A new addressing mode is rejected.
  TTS_EXPECT_NOT_COMPILES(
      coll, { kwk::view(kwk::source = coll, kwk::callable = [](auto) -> float { return 0.f; }); });
  TTS_EXPECT_NOT_COMPILES(coll, { kwk::view(kwk::source = coll, kwk::traversal = kwk::affine); });
  // A parametric traversal cannot be re-based : the curve over the sub-region is not the
  // source's curve restricted to the slice.
  auto morton = kwk::view(kwk::source = ref, kwk::shape {2_c, 2_c}, kwk::traversal = kwk::morton);
  TTS_EXPECT_NOT_COMPILES(morton, { kwk::view(kwk::source = morton, kwk::offset = 1); });
  // The same refusal is the builder's signature constraint when the bag is built directly (the
  // one route no factory / operator[] gate sees).
  TTS_EXPECT_NOT_COMPILES(
      morton, { (kwk::builder(kwk::options {kwk::source = morton, kwk::offset = 1})); });
  std::array<int, 6> keys = {0, 1, 2, 3, 4, 5};
  TTS_EXPECT_NOT_COMPILES(coll, {
    kwk::view(kwk::source = coll, kwk::finder = kwk::associative(keys, std::size_t {0}));
  });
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
  TTS_EXPECT_NOT_COMPILES(coll, { kwk::view(kwk::source = coll, kwk::shape {8_c}); });

  // A product keeps the base's record count (a smaller shape is not a fit either). The base
  // carries an explicit static shape so the record count is decided at the type level.
  using K            = kumi::tuple<float, double>;
  std::vector<K> src = {
      {1.f, 10.},
      {2.f, 20.},
      {3.f, 30.},
      {4.f, 40.}
  };
  auto sa = kwk::table(kwk::source = src, kwk::of_shape = kwk::shape {4_c});
  TTS_EXPECT_NOT_COMPILES(sa, { kwk::view(kwk::source = sa, kwk::shape {2_c}); });
};

TTS_CASE("Managed view : the base's order is recovered from its layout")
{
  using namespace kwk::literals;

  float ref[ 4 ] = {1.f, 2.f, 3.f, 4.f};
  // The stored layout (shape {2,2}, stride {1,2}) is the canonical column-major one : the
  // recovered order is column-major, and the view addresses the region accordingly. The fill
  // scatters the source's walk to the strided slots — slot i + 2j holds the (i*2 + j)-th
  // element — so the view's readout is the table's own walk-ordered readout.
  auto  base =
      kwk::table(kwk::source = ref, kwk::shape {2_c, 2_c}, kwk::of_stride = kwk::stride {1_c, 2_c});

  auto v = kwk::view(kwk::source = base);
  for(std::size_t i = 0; i < 2; ++i)
    for(std::size_t j = 0; j < 2; ++j) TTS_EQUAL((v[ i, j ]), ref[ 2 * i + j ]);
};

TTS_CASE("Managed view : a gapped-stride base is a valid table, not a managed base")
{
  using namespace kwk::literals;

  // A stride that is canonical for NO order (row-major {3,1}, column-major {1,2} over {2,3})
  // is a gapped free embedding (cosize 8 over 6 positions) : the owning table sizes its region
  // by the cosize and scatters each source element to its position's strided slot, so it
  // builds — but the order recovery still fails, so the base is not a managed base at the
  // type level.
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
  TTS_EXPECT_NOT_COMPILES(base, { kwk::view(kwk::source = base); });
  TTS_EXPECT_NOT_COMPILES(base, { kwk::table(kwk::source = base); });

  // KWK_ERROR throws its message string (a `char const*`), not a `std::string` : a borrowed
  // view's stride cosize overrunning the source's extent is rejected at runtime (the cosize 8
  // of {3,2} over {2,3} runs past the 6 elements it would borrow).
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

  // A table over the collection with a gapped stride {4,1} : it owns the cosize-7 region and
  // fills one source record per position (the source's own row-major walk), so position
  // (i, j) reads back the (i*3 + j)-th record.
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

  // A generator over a gapped stride {4,1} : the fill scatters the callable's values through
  // the positions — each position's slot holds the callable applied at that slot — so a read
  // at (i, j) resolves slot 4i + j and returns `gen(4i + j)`. The gap (slot 3) holds the
  // default-init: no position resolves it.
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
  // a value, so it is decided here even over fully static geometry ; the type-level fit compares
  // against the source's FULL region, not the re-based remainder).
  TTS_THROW((kwk::view(kwk::source = base, kwk::offset = 1)), char const*);

  // The offset itself running past the last element is the earlier, distinct rejection.
  TTS_THROW((kwk::view(kwk::source = base, kwk::offset = 5)), char const*);

  // The exact-fit boundary : anchoring at element 1 over a 3-element shape reads the tail
  // [1, 4) of the source and is accepted.
  auto tail = kwk::view(kwk::source = base, kwk::of_shape = kwk::shape {3_c}, kwk::offset = 1);
  TTS_EQUAL(tail->size(), 3u);
  TTS_EQUAL(tail[ 0 ], 2.f);
  TTS_EQUAL(tail[ 2 ], 4.f);
};

TTS_CASE("Managed view : a re-based slice stride that overruns the source is rejected")
{
  using namespace kwk::literals;

  float ref[ 8 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f, 8.f};
  auto  base     = kwk::view(kwk::source = ref, kwk::shape {2_c, 4_c}); // 8 elements (0..7)

  // A re-based sub-view carries the SLICE's own stride in `of_stride` (a slicer / partial index) :
  // the flat span it addresses is the stride's cosize over the merged shape, not shp.size(). A
  // stride {1,4} over {2,2} spans cosize = 1 + (2-1)*1 + (2-1)*4 = 6 flat elements. Anchoring at
  // element 3 leaves only 5 (8 - 3), so the span overruns the source and is rejected (it used to
  // read one element past the source).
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
                         kwk::storage_order = kwk::aosoa_order);

  // A re-tile that changes the inner block length ({2,2}, block 2 over the source's block 4)
  // paces the leaves through a mismatched block and is rejected.
  TTS_THROW((kwk::view(kwk::source = base, kwk::of_shape = kwk::shape {2_c, 2_c}, kwk::offset = 1)),
            char const*);

  // An anchor inside a block (one row, offset 1 over block length 4, the element fit passing) is
  // rejected for not landing on a block boundary.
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

  // A 2 x 4 product table laid out AoSoA (the field run grouped over the innermost axis) : the
  // per-leaf byte address is not a flat record index, so the fill must read each leaf through the
  // source's own topology at the rebase offset, not a position copy through a re-based view.
  auto base = kwk::table(kwk::source        = src,
                         kwk::of_shape      = kwk::shape {2_c, 4_c},
                         kwk::storage_order = kwk::aosoa_order);

  // Re-tile the source to 2 x 2 and anchor at record 1 : the table owns a fresh region filled from
  // the source's records [1, 5) — logical (i, j) is source record 1 + 2 * i + j.
  auto t = kwk::table(kwk::source = base, kwk::of_shape = kwk::shape {2_c, 2_c}, kwk::offset = 1);
  TTS_EQUAL(t->size(), 4u);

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

TTS_CASE("Managed view : a field view over a blocked (AoSoA) parent rebases block-wise")
{
  using namespace kwk::literals;
  using K = kumi::tuple<double, double>;

  std::vector<K> src;
  for(int r = 0; r < 8; ++r)
    src.push_back(K {static_cast<double>(r), 10. * static_cast<double>(r)});

  // A 2 x 4 product table laid out AoSoA (the field run grouped over the innermost axis, block
  // length W = 4). The field view keeps the parent's blocked axes whole, so a sub-view re-based
  // off the field reads the sub-region through that blocked readout : it composes only when it
  // keeps the source's block structure, or the builder rejects it (the misread the gate prevents
  // is the flat walk landing in the sibling field's block).
  auto base = kwk::table(kwk::source        = src,
                         kwk::of_shape      = kwk::shape {2_c, 4_c},
                         kwk::storage_order = kwk::aosoa_order);
  auto f1   = kwk::get<0>(base);
  TTS_TYPE_IS(std::remove_cvref_t<decltype(f1)>::value_type, double);

  // The full field view reads the x values through the parent's blocked axes.
  for(std::size_t i = 0; i < 2; ++i)
    for(std::size_t j = 0; j < 4; ++j) TTS_EQUAL((f1[ i, j ]), static_cast<double>(i * 4 + j));
  TTS_EQUAL((f1[ 1, 3 ]), 7.);

  // A STATIC window paces the source's blocked walk : a whole row is one block of W anchored on a
  // block boundary, so it composes and reads that block's records.
  auto row0 = f1[ 0 ];
  auto row1 = f1[ 1 ];
  TTS_EQUAL(row0->shape(), (kwk::shape {4_c}));
  for(std::size_t j = 0; j < 4; ++j)
  {
    TTS_EQUAL((row0[ j ]), static_cast<double>(j));
    TTS_EQUAL((row1[ j ]), 4. + static_cast<double>(j));
  }

  // A DYNAMIC window (a slicer) hides the runtime block in its shape, so its own axes fall back
  // to the flat walk : valid only while the window's span stays inside the source block the
  // rebase offset anchors in. A full row (span W), a half row (span 2) and a MID-BLOCK half row
  // (the anchor 1 inside the block plus span 2 stays inside : 1 + 2 <= 4) all stay inside.
  auto win = f1[ kwk::slicer {1, 2, 1}, kwk::slicer {0, 4, 1} ];
  for(std::size_t j = 0; j < 4; ++j) TTS_EQUAL((win[ 0, j ]), 4. + static_cast<double>(j));
  auto fwin = f1[ kwk::slicer {0, 1, 1}, kwk::slicer {0, 2, 1} ];
  TTS_EQUAL((fwin[ 0, 0 ]), 0.);
  TTS_EQUAL((fwin[ 0, 1 ]), 1.);
  auto mid = f1[ kwk::slicer {0, 1, 1}, kwk::slicer {1, 3, 1} ];
  TTS_EQUAL((mid[ 0, 0 ]), 1.);
  TTS_EQUAL((mid[ 0, 1 ]), 2.);

  // Crossing a block boundary, the flat walk lands in the sibling field's block and misreads the
  // records, so the gate rejects the window at the factory : a 2 x 2 slicer window spans both
  // blocks, a MID-BLOCK 2 x 2 window (offset 1, span 6 : 1 + 6 > 4) crosses the block, a static
  // 2 x 2 re-tile claims a block of 2 over the source's 4, a product's 2 x 2 slicer window
  // crosses the field boundary, and an interior anchor (offset 1) lands mid-block.
  TTS_THROW((f1[ kwk::slicer {0, 2, 1}, kwk::slicer {0, 2, 1} ]), char const*);
  TTS_THROW((f1[ kwk::slicer {0, 2, 1}, kwk::slicer {1, 3, 1} ]), char const*);
  TTS_THROW((kwk::builder(kwk::options {
                kwk::source = f1, kwk::of_shape = kwk::shape {2_c, 2_c},
                      kwk::offset = 0
  })),
            char const*);
  TTS_THROW((base[ kwk::slicer {0, 2, 1}, kwk::slicer {0, 2, 1} ]), char const*);
  TTS_THROW((kwk::builder(kwk::options {
                kwk::source = f1, kwk::of_shape = kwk::shape {1_c, 4_c},
                      kwk::offset = 1
  })),
            char const*);
};
