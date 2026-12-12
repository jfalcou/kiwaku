//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>
#include <algorithm>
#include <array>
#include <vector>

//==================================================================================================
// Uniform (scalar-kind) tables : an owning `kwk::table` over a single leaf. Coverage : the flat
// index space of higher-dimensional tensors, the sliced / partial-index sub-views (which borrow
//==================================================================================================

TTS_CASE("Scalar table : subscript, slicer and boundary-agnostic indexing")
{
  using kwk::_;
  using namespace kwk::literals;

  float       ref[ 7 ]  = {1, 2, 3, 4, 5, 6, 7};
  float const cref[ 7 ] = {1, 2, 3, 4, 5, 6, 7};

  auto        sz        = 7;
  auto        v         = kwk::table(kwk::source = ref, kwk::shape {sz});

  for(std::size_t i = 0; i < static_cast<std::size_t>(v->size()); ++i) TTS_EQUAL(v[ i ], ref[ i ]);
  TTS_EXPECT_COMPILES(v, { v[ 0 ] = 3.f; });

  auto w = kwk::table(kwk::source = cref, kwk::shape {sz});
  for(std::size_t i = 0; i < static_cast<std::size_t>(w->size()); ++i) TTS_EQUAL(w[ i ], cref[ i ]);
  TTS_EXPECT_NOT_COMPILES(w, { w[ 0 ] = 3.f; });

  auto sl1 = kwk::to_slicer(_);
  auto sl2 = kwk::to_slicer(2);
  auto sl3 = kwk::to_slicer(2_c);
  auto sl4 = kwk::slicer {2, 6, 2};
  auto sl5 = kwk::end / 2;

  auto vs1 = v[ sl1 ];
  for(std::size_t i = 0; i < static_cast<std::size_t>(vs1->size()); ++i)
    TTS_EQUAL(vs1[ i ], ref[ i ]);

  auto vs2 = v[ sl2 ];
  for(std::size_t i = 2; i < static_cast<std::size_t>(vs2->size()); ++i)
    TTS_EQUAL(vs2[ i ], ref[ i ]);

  auto vs3 = v[ sl3 ];
  for(std::size_t i = 2; i < static_cast<std::size_t>(vs3->size()); ++i)
    TTS_EQUAL(vs3[ i ], ref[ i ]);

  auto vs4 = v[ sl4 ];
  for(auto i = sl4.start(); i < sl4.stop(); i += sl4.step())
    TTS_EQUAL(vs4[ (i - sl4.start()) / sl4.step() ], ref[ i ]);

  auto vs5 = v[ sl5 ];
  for(std::size_t i = 0; i < static_cast<std::size_t>(vs5->size()); ++i)
    TTS_EQUAL(vs5[ i ], ref[ i ]);

  TTS_TYPE_IS(typename decltype(vs1)::source_type, typename decltype(v)::source_type);
  TTS_TYPE_IS(typename decltype(vs2)::source_type, typename decltype(v)::source_type);
  TTS_TYPE_IS(typename decltype(vs3)::source_type, typename decltype(v)::source_type);
  TTS_TYPE_IS(typename decltype(vs4)::source_type, typename decltype(v)::source_type);
  TTS_TYPE_IS(typename decltype(vs5)::source_type, typename decltype(v)::source_type);
};

//==================================================================================================
// Higher-dimensional flat tensors : ndim/size/shape, row-major element order, write-through.
//==================================================================================================

TTS_CASE("Scalar table : 3D tensor index space, element order, write-through")
{
  using namespace kwk::literals;

  std::vector<int> src(2 * 3 * 4);
  for(std::size_t k = 0; k < src.size(); ++k) src[ k ] = static_cast<int>(k);

  auto t = kwk::table(kwk::source = src, kwk::shape {2_c, 3_c, 4_c});

  TTS_EQUAL(t->ndim, 3);
  TTS_EQUAL(t->size(), 24);
  TTS_EQUAL(t->shape(), (kwk::shape {2_c, 3_c, 4_c}));
  TTS_TYPE_IS(std::decay_t<decltype(t->kind())>::element_type, int);

  // Row-major : flat(i,j,k) = i*12 + j*4 + k.
  TTS_EQUAL((t[ 0, 0, 0 ]), 0);
  TTS_EQUAL((t[ 0, 2, 3 ]), 11);
  TTS_EQUAL((t[ 1, 0, 0 ]), 12);
  TTS_EQUAL((t[ 1, 2, 3 ]), 23);

  // Write-through into the owning region.
  t[ 1, 1, 3 ] = 900;
  TTS_EQUAL((t[ 1, 1, 3 ]), 900);
  TTS_EQUAL((t[ 1, 1, 2 ]), 18);
};

TTS_CASE("Scalar table : 4D tensor deep index space and row-major order")
{
  using namespace kwk::literals;

  std::vector<int> src(2 * 2 * 2 * 2);
  for(std::size_t k = 0; k < src.size(); ++k) src[ k ] = static_cast<int>(k);

  auto t = kwk::table(kwk::source = src, kwk::shape {2_c, 2_c, 2_c, 2_c});

  TTS_EQUAL(t->ndim, 4);
  TTS_EQUAL(t->size(), 16);

  // flat(i,j,k,l) = i*8 + j*4 + k*2 + l.
  TTS_EQUAL((t[ 0, 0, 0, 1 ]), 1);
  TTS_EQUAL((t[ 0, 1, 1, 0 ]), 6);
  TTS_EQUAL((t[ 1, 0, 1, 1 ]), 11);
  TTS_EQUAL((t[ 1, 1, 1, 1 ]), 15);
};

TTS_CASE("Scalar table : 2D matrix row tile via partial index, shape/stride + write-through")
{
  using namespace kwk::literals;

  std::vector<int> src(2 * 3);
  for(std::size_t k = 0; k < src.size(); ++k) src[ k ] = static_cast<int>(k);

  auto m = kwk::table(kwk::source = src, kwk::shape {2_c, 3_c});

  TTS_EQUAL(m->ndim, 2);
  TTS_EQUAL(m->size(), 6);

  // Partial index m[i] selects row i as a 1x3 tile view over the same storage.
  auto row = m[ 1 ];
  TTS_EQUAL(row->ndim, 1);
  TTS_EQUAL(row->size(), 3);
  TTS_EQUAL(row->shape(), (kwk::shape {3_c}));
  TTS_EQUAL(row->stride(), (kwk::stride {1_c}));
  TTS_EQUAL(row[ 0 ], 3);
  TTS_EQUAL(row[ 2 ], 5);

  // Writing through the row tile aliases the parent matrix.
  row[ 1 ] = 777;
  TTS_EQUAL(row[ 1 ], 777);
  TTS_EQUAL((m[ 1, 1 ]), 777);
  TTS_EQUAL((m[ 0, 1 ]), 1);
};

TTS_CASE("Scalar table : partial index returns a tile view over the same bytes")
{
  using namespace kwk::literals;

  std::vector<int> src(2 * 3);
  for(std::size_t k = 0; k < src.size(); ++k) src[ k ] = static_cast<int>(k);

  auto m    = kwk::table(kwk::source = src, kwk::shape {2_c, 3_c});

  auto row0 = m[ 0 ];
  row0[ 2 ] = 444;
  TTS_EQUAL((m[ 0, 2 ]), 444); // aliases parent
  TTS_EQUAL((m[ 1, 2 ]), 5);   // row 1 untouched
};

TTS_CASE("Scalar table : slicer keeps a borrowed, write-through sub-view")
{
  using namespace kwk::literals;

  std::vector<int> src(8);
  for(std::size_t k = 0; k < src.size(); ++k) src[ k ] = static_cast<int>(k);

  auto v = kwk::table(kwk::source = src, kwk::shape {8_c});

  auto s = v[ kwk::slicer {2, 6, 1} ];
  TTS_EQUAL(s->size(), 4);
  TTS_EQUAL(s[ 0 ], 2);
  TTS_EQUAL(s[ 3 ], 5);

  // Writing through the slice is visible in the parent and vice-versa.
  s[ 1 ] = 777;
  TTS_EQUAL(s[ 1 ], 777);
  TTS_EQUAL(v[ 3 ], 777);
  v[ 3 ] = 333;
  TTS_EQUAL(s[ 1 ], 333);
};

TTS_CASE("Scalar table : a borrow from an owning rvalue is an expiring view")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {1, 2, 3, 4, 5, 6};
  auto  t        = kwk::table(kwk::source = ref, kwk::shape {2_c, 3_c});
  auto  v        = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});
  auto  t1       = kwk::table(kwk::source = ref, kwk::shape {6_c});
  auto  v1       = kwk::view(kwk::source = ref, kwk::shape {6_c});
  auto  h        = kwk::table(kwk::shape {2, 3}, kwk::as<float>());
  auto  s        = kwk::slicer {1, 4, 1};

  auto  row   = kwk::table(kwk::source = kwk::table(kwk::source = ref, kwk::shape {2_c, 3_c})[ 1 ]);
  auto  slice = kwk::table(kwk::source = kwk::table(kwk::source = ref, kwk::shape {6_c})[ s ]);
  TTS_EQUAL(row[ 0 ], 4.f);
  TTS_EQUAL(row[ 2 ], 6.f);
  TTS_EQUAL(slice[ 0 ], 2.f);
  TTS_EQUAL(slice[ 2 ], 4.f);

  TTS_EXPECT_COMPILES(t, { t[ 1 ][ 0 ]; });
  TTS_EXPECT_COMPILES(t, { t[ kumi::tuple {1} ][ 0 ]; });
  TTS_EXPECT_COMPILES(t, { std::move(t)[ (kumi::tuple {1, 2}) ]; });
  TTS_EXPECT_COMPILES(t1, s, { t1[ s ][ 0 ]; });
  TTS_EXPECT_COMPILES(t, { kwk::view(kwk::source = t); });
  TTS_EXPECT_COMPILES(t1, { std::move(t1)[ 2 ]; });
  TTS_EXPECT_COMPILES(t, { kwk::table(kwk::source = std::move(t)[ 1 ]); });
  TTS_EXPECT_COMPILES(h, { kwk::table(kwk::source = std::move(h)[ 1 ]); });
  TTS_EXPECT_NOT_COMPILES(t, { std::move(t)[ 1 ][ 0 ]; });
  TTS_EXPECT_NOT_COMPILES(t, { std::move(t)[ kumi::tuple {1} ][ 0 ]; });
  TTS_EXPECT_NOT_COMPILES(h, { std::move(h)[ 1 ][ 0 ]; });
  TTS_EXPECT_NOT_COMPILES(t1, s, { std::move(t1)[ s ][ 0 ]; });
  TTS_EXPECT_NOT_COMPILES(t, { kwk::view(kwk::source = std::move(t)[ 1 ]); });
  TTS_EXPECT_NOT_COMPILES(t, { kwk::view(kwk::source = std::move(t)); });
  TTS_EXPECT_NOT_COMPILES(t, { kwk::builder(std::move(t).options()); });
  TTS_EXPECT_COMPILES(t, { kwk::table(kwk::source = std::move(t)); });
  TTS_EXPECT_COMPILES(t, { kwk::builder(t.options()); });

  TTS_EXPECT_COMPILES(v, { std::move(v)[ 1 ][ 0 ]; });
  TTS_EXPECT_COMPILES(v1, s, { std::move(v1)[ s ][ 0 ]; });
  TTS_EXPECT_COMPILES(v, { kwk::view(kwk::source = std::move(v)); });
};

TTS_CASE("Scalar table : empty (0-sized) region keeps its kind and shape")
{
  using namespace kwk::literals;

  // Dynamic 0-sized owning region : no elements, but the kind + shape still hold.
  auto t = kwk::table(kwk::allocator = kwk::heap, kwk::as<float>(), kwk::shape {0u});
  TTS_EQUAL(t->size(), kwk::config::size_type {0});
  TTS_EQUAL(t.ndim, 1);
  TTS_EQUAL(t->shape(), (kwk::shape {0u}));
  TTS_EQUAL(t->kind(), (kwk::as<float>()));
};

TTS_CASE("Scalar table : a 0-dimensional region is the single-element walk")
{
  // A 0-D scalar space : the empty axes name no element, so the region is sized as the plain
  // `count * sizeof(E)` walk (count = 1) — not through the axes.
  auto t = kwk::table(kwk::as<double>(), kwk::of_shape = kwk::shape {});
  TTS_EQUAL(t.ndim, 0);
  TTS_EQUAL(t->size(), kwk::config::size_type {1});
};
