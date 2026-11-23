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

//==================================================================================================
// Managed views : a `kwk::view` / `kwk::table` over a collection derives its bag from the base's
// own components (kind, the order recovered from the base's stored layout, shape, traversal),
// the user's options overwrite them only where compatible, and the storage is borrowed (view) or
// byte-copied (table). The frozen traversal is rejected at the factory signature (SFINAE-soft),
// the runtime residuals (a dynamic-shape canonicality / region fit, a non-canonical user
// stride) throw.
//==================================================================================================

TTS_CASE("Managed view : a view over a collection borrows the base's region")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  coll     = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});

  // No user option : the kind / order / shape / traversal all ride from the base.
  auto  v        = kwk::view(kwk::base = coll);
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

  auto  v        = kwk::view(kwk::base = coll, kwk::shape {3_c, 2_c});
  TTS_EQUAL(v.ndim, 2);
  for(std::size_t i = 0; i < 3; ++i)
    for(std::size_t j = 0; j < 2; ++j) TTS_EQUAL((v[ i, j ]), ref[ i * 2 + j ]);
};

TTS_CASE("Managed view : the boundary rides from the base, a user boundary replaces it")
{
  using namespace kwk::literals;

  float ref[ 3 ] = {1.f, 2.f, 3.f};
  auto  base     = kwk::view(kwk::source = ref, kwk::shape {3_c}, kwk::clamp);

  // Inherited : the out-of-range reads clamp, as the base's boundary does.
  auto  v        = kwk::view(kwk::base = base);
  TTS_EQUAL(v[ -1 ], 1.f);
  TTS_EQUAL(v[ 3 ], 3.f);

  // Replaced, never composed : the user's boundary is the only one in the pipeline. Mirror over
  // extent 3 folds on period 2*(E-1) = 4 : -1 and 3 both land on 1, -2 on 2, 4 on 0.
  auto w = kwk::view(kwk::base = base, kwk::mirror);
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

  auto  v         = kwk::view(kwk::base = base);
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

  auto v  = kwk::view(kwk::base = sa);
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

  auto v = kwk::view(kwk::base = aos);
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

  auto t  = kwk::table(kwk::base = sa);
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

TTS_CASE("Managed view : a tiled base rides its nested shape (a re-shape is rejected)")
{
  using namespace kwk::literals;

  float ref[ 12 ] = {0.f, 1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f, 8.f, 9.f, 10.f, 11.f};
  auto  base      = kwk::table(kwk::source = ref,
                               kwk::shape {
                                   3_c, kwk::shape {2_c, 2_c}
  });

  auto  v         = kwk::view(kwk::base = base);
  TTS_EQUAL(v->size(), 12u);
  for(std::size_t i = 0; i < 3; ++i)
    for(std::size_t ti = 0; ti < 2; ++ti)
      for(std::size_t tj = 0; tj < 2; ++tj) TTS_EQUAL((v[ i, ti, tj ]), ref[ i * 4 + ti * 2 + tj ]);

  // A re-shape needs a flat base (one contiguous, canonically-strided region).
  TTS_EXPECT_NOT_COMPILES(base, { kwk::view(kwk::base = base, kwk::shape {12_c}); });
};

TTS_CASE("Managed view : the frozen traversal is rejected")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  coll     = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});

  // The kind is the base's.
  TTS_EXPECT_NOT_COMPILES(coll, { kwk::view(kwk::base = coll, kwk::as<double>()); });
  // The storage order is the base's.
  TTS_EXPECT_NOT_COMPILES(
      coll, { kwk::view(kwk::base = coll, kwk::storage_order = kwk::column_major_order); });
  // The base origin is the base's.
  TTS_EXPECT_NOT_COMPILES(coll, { kwk::view(kwk::base = coll, kwk::base_index = kumi::index<1>); });
  // A new addressing mode is rejected.
  TTS_EXPECT_NOT_COMPILES(
      coll, { kwk::view(kwk::base = coll, kwk::callable = [](auto) -> float { return 0.f; }); });
  TTS_EXPECT_NOT_COMPILES(coll, { kwk::view(kwk::base = coll, kwk::traversal = kwk::affine); });
  std::array<int, 6> keys = {0, 1, 2, 3, 4, 5};
  TTS_EXPECT_NOT_COMPILES(coll, {
    kwk::view(kwk::base = coll, kwk::finder = kwk::associative(keys, std::size_t {0}));
  });
  // A function-backed base owns no addressable region : it is not a base at all.
  auto gen = kwk::generator([](auto n) { return static_cast<int>(n); }, kwk::shape {4_c});
  TTS_EXPECT_NOT_COMPILES(gen, { kwk::view(kwk::base = gen); });
  // A byte `source` is a different route : a managed bag may not carry one alongside the base.
  TTS_EXPECT_NOT_COMPILES(coll, { kwk::view(kwk::base = coll, kwk::source = ref); });
};

TTS_CASE("Managed view : a region that does not fit the base's is rejected")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  coll     = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});

  // Too large : 8 floats need 32 bytes, the base's region holds 24.
  TTS_EXPECT_NOT_COMPILES(coll, { kwk::view(kwk::base = coll, kwk::shape {8_c}); });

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
  TTS_EXPECT_NOT_COMPILES(sa, { kwk::view(kwk::base = sa, kwk::shape {2_c}); });
};

TTS_CASE("Managed view : the base's order is recovered from its layout")
{
  using namespace kwk::literals;

  float ref[ 4 ] = {1.f, 2.f, 3.f, 4.f};
  // The stored layout (shape {2,2}, stride {1,2}) is the canonical column-major one : the
  // recovered order is column-major, and the view addresses the region accordingly.
  auto  base =
      kwk::table(kwk::source = ref, kwk::shape {2_c, 2_c}, kwk::of_stride = kwk::stride {1_c, 2_c});

  auto v = kwk::view(kwk::base = base);
  for(std::size_t i = 0; i < 2; ++i)
    for(std::size_t j = 0; j < 2; ++j) TTS_EQUAL((v[ i, j ]), ref[ i + 2 * j ]);
};

TTS_CASE("Managed view : a non-canonical-stride base is rejected")
{
  using namespace kwk::literals;

  // A stride that is canonical for NO order (row-major {3,1}, column-major {1,2} over {2,3}) :
  // the order recovery fails, so the base is not a managed base at the type level.
  float ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  base =
      kwk::table(kwk::source = ref, kwk::shape {2_c, 3_c}, kwk::of_stride = kwk::stride {3_c, 2_c});
  TTS_EXPECT_NOT_COMPILES(base, { kwk::view(kwk::base = base); });
  TTS_EXPECT_NOT_COMPILES(base, { kwk::table(kwk::base = base); });

  // KWK_ERROR throws its message string (a `char const*`), not a `std::string` : a user stride
  // that is not the canonical one for the merged shape is rejected at runtime.
  auto coll = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});
  TTS_THROW((kwk::view(kwk::base = coll, kwk::of_stride = kwk::stride {3_c, 2_c})), char const*);
};
