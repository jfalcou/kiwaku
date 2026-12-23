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
#include <span>
#include <vector>

//==================================================================================================
// Uniform scalar-kind views: a borrowed kwk::view over a single leaf, with no owning storage and
// re-based addressing over the borrowed bytes.
//==================================================================================================

TTS_CASE("Scalar view : subscript, slicer and read-only const source")
{
  using kwk::_;
  using namespace kwk::literals;

  float       ref[ 7 ]  = {1, 2, 3, 4, 5, 6, 7};
  float const cref[ 7 ] = {1, 2, 3, 4, 5, 6, 7};

  auto        sz        = 7;
  auto        v         = kwk::view(kwk::source = ref, kwk::shape {sz});

  for(std::size_t i = 0; i < static_cast<std::size_t>(v->size()); ++i) TTS_EQUAL(v[ i ], ref[ i ]);
  TTS_EXPECT_COMPILES(v, { v[ 0 ] = 3.f; });

  auto w = kwk::view(kwk::source = cref, kwk::shape {sz});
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
  TTS_EQUAL(vs5->size(), kwk::config::size_type {1});
  TTS_EQUAL(vs5[ 0 ], ref[ 3 ]);

  TTS_TYPE_IS(typename decltype(vs1)::source_type, typename decltype(v)::source_type);
  TTS_TYPE_IS(typename decltype(vs2)::source_type, typename decltype(v)::source_type);
  TTS_TYPE_IS(typename decltype(vs3)::source_type, typename decltype(v)::source_type);
  TTS_TYPE_IS(typename decltype(vs4)::source_type, typename decltype(v)::source_type);
  TTS_TYPE_IS(typename decltype(vs5)::source_type, typename decltype(v)::source_type);
};

TTS_CASE("Scalar view : indexes(dim) range and slicer composition")
{
  using kwk::_;
  using namespace kwk::literals;

  float       ref[ 7 ]  = {1, 2, 3, 4, 5, 6, 7};
  float const cref[ 7 ] = {1, 2, 3, 4, 5, 6, 7};

  auto        sz        = 7;
  auto        v         = kwk::view(kwk::source = ref, kwk::shape {sz});

  // indexes(dim) enumerates the dim's index range ; indexing through it reads every element.
  for(auto i: v->indexes(0)) TTS_EQUAL(v[ i ], ref[ i ]);
  TTS_EXPECT_COMPILES(v, { v[ 0 ] = 3.f; });

  auto w = kwk::view(kwk::source = cref, kwk::shape {sz});
  for(auto i: w->indexes(0)) TTS_EQUAL(w[ i ], cref[ i ]);
  TTS_EXPECT_NOT_COMPILES(w, { w[ 0 ] = 3.f; });

  // A slicer applied to the index range yields the sliced index range.
  auto sl1 = kwk::to_slicer(_);
  auto sl2 = kwk::to_slicer(2);
  auto sl3 = kwk::to_slicer(2_c);
  auto sl4 = kwk::slicer {2, 6, 2};
  auto sl5 = kwk::end / 2;

  for(auto i: v->indexes(0)[ sl1 ]) TTS_EQUAL(v[ i ], ref[ i ]);
  for(auto i: v->indexes(0)[ sl2 ]) TTS_EQUAL(v[ i ], ref[ i ]);
  for(auto i: v->indexes(0)[ sl3 ]) TTS_EQUAL(v[ i ], ref[ i ]);
  for(auto i: v->indexes(0)[ sl4 ]) TTS_EQUAL(v[ i ], ref[ i ]);
  for(auto i: v->indexes(0)[ sl5 ]) TTS_EQUAL(v[ i ], ref[ i ]);
};

//==================================================================================================
// View-constraint soundness : the borrowed backend carries the constness of the source, and the
// re-base (slicing) never const-casts a read-only source.
//==================================================================================================
TTS_CASE("Scalar view : kwk::fill writes through the borrowed region (no owning storage)")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {0.f};
  auto  v        = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});

  // Filling a view allocates nothing : every cell lands in the user's own array.
  kwk::fill(v, 5.5f);

  for(int i = 0; i < 6; ++i) TTS_EQUAL(ref[ i ], 5.5f);
};

TTS_CASE("Scalar view : const-storage soundness — a read-only source stays non-writable")
{
  using namespace kwk::literals;

  float       ref[ 4 ]  = {1, 2, 3, 4};
  float const cref[ 4 ] = {1, 2, 3, 4};

  // A mutable view is writable...
  auto        v         = kwk::view(kwk::source = ref, kwk::shape {4});
  TTS_EXPECT_COMPILES(v, { v[ 0 ] = 9.f; });

  // ...even through a sliced sub-view (the sub-view re-points the same mutable backend).
  auto vs = v[ kwk::to_slicer(1_c) ];
  TTS_EXPECT_COMPILES(vs, { vs[ 0 ] = 9.f; });
  vs[ 0 ] = 9.f;
  TTS_EQUAL(v[ 1 ], 9.f);

  // A read-only source is non-writable, even when an explicit mutable kind is requested : the
  // constness comes from the borrowed storage type, not from the `kind` setting.
  auto w = kwk::view(kwk::source = cref, kwk::shape {4}, kwk::as<float>());
  TTS_EXPECT_NOT_COMPILES(w, { w[ 0 ] = 9.f; });

  // Slices of a read-only source carry the read-only backend (the re-pointed pointer keeps its
  // constness — nothing const_casts it away).
  auto ws = w[ kwk::to_slicer(1_c) ];
  TTS_EXPECT_NOT_COMPILES(ws, { ws[ 0 ] = 9.f; });

  // Reading a read-only source is still fine.
  TTS_EQUAL(w[ 0 ], 1.f);
};

TTS_CASE("Scalar view : a temporary owning range does not compile as a source")
{
  std::vector<float>   v(6);
  std::array<float, 6> a {};
  std::span<float>     s(v);

  TTS_EXPECT_COMPILES(v, { kwk::view(kwk::source = v, kwk::shape {6}); });
  TTS_EXPECT_COMPILES(a, { kwk::view(kwk::source = a); });
  TTS_EXPECT_COMPILES(s, { kwk::view(kwk::source = std::move(s), kwk::shape {6}); });
  TTS_EXPECT_COMPILES(v, { kwk::table(kwk::source = std::move(v), kwk::shape {6}); });
  TTS_EXPECT_NOT_COMPILES(v, { kwk::view(kwk::source = std::move(v), kwk::shape {6}); });
  TTS_EXPECT_NOT_COMPILES(a, { kwk::view(kwk::source = std::move(a)); });
};

TTS_CASE("Scalar view : a view without a source or a callable does not compile")
{
  using namespace kwk::literals;
  auto shp = kwk::shape {4_c};
  auto f   = [](auto i) { return static_cast<float>(i); };

  TTS_EXPECT_COMPILES(shp, f, { kwk::view(kwk::of_shape = shp, kwk::callable = f); });
  TTS_EXPECT_NOT_COMPILES(shp, { kwk::view(kwk::of_shape = shp, kwk::as<float>()); });
  TTS_EXPECT_NOT_COMPILES(shp, { kwk::view(kwk::of_shape = shp); });
  TTS_EXPECT_NOT_COMPILES(shp, { kwk::view(kwk::of_shape = shp, kwk::allocator = kwk::heap); });
};

TTS_CASE(
    "A view over a multi-dimensional array has the array's static shape, the outer extent first")
{
  using namespace kwk::literals;

  int c_array[ 2 ][ 3 ] = {
      {1, 2, 3},
      {4, 5, 6}
  };
  auto nested = std::array<std::array<int, 3>, 2> {
      {{1, 2, 3}, {4, 5, 6}}
  };

  auto vc = kwk::view(kwk::source = c_array);
  auto vn = kwk::view(kwk::source = nested);

  TTS_TYPE_IS(std::remove_cvref_t<decltype(vc->shape())>, decltype(kwk::shape {2_c, 3_c}));
  TTS_TYPE_IS(std::remove_cvref_t<decltype(vn->shape())>, decltype(kwk::shape {2_c, 3_c}));
  for(std::ptrdiff_t i = 0; i < 2; ++i)
    for(std::ptrdiff_t j = 0; j < 3; ++j)
    {
      TTS_EQUAL((vc[ i, j ]), c_array[ i ][ j ]);
      TTS_EQUAL((vn[ i, j ]), nested[ static_cast<std::size_t>(i) ][ static_cast<std::size_t>(j) ]);
    }

  auto t = kwk::table(kwk::source = c_array);
  TTS_TYPE_IS(std::remove_cvref_t<decltype(t->shape())>, decltype(kwk::shape {2_c, 3_c}));
  TTS_EQUAL((t[ 1, 0 ]), 4);
  TTS_EQUAL((t[ 0, 2 ]), 3);
};

TTS_CASE("kwk::table copies a nested array by position into a column-major table")
{
  int c_array[ 2 ][ 3 ] = {
      {1, 2, 3},
      {4, 5, 6}
  };
  auto nested = std::array<std::array<int, 3>, 2> {
      {{1, 2, 3}, {4, 5, 6}}
  };

  auto tc = kwk::table(kwk::source = c_array, kwk::storage_order = kwk::order::column_major);
  auto tn = kwk::table(kwk::source = nested, kwk::storage_order = kwk::order::column_major);

  for(std::ptrdiff_t i = 0; i < 2; ++i)
    for(std::ptrdiff_t j = 0; j < 3; ++j)
    {
      TTS_EQUAL((tc[ i, j ]), c_array[ i ][ j ]);
      TTS_EQUAL((tn[ i, j ]), nested[ static_cast<std::size_t>(i) ][ static_cast<std::size_t>(j) ]);
    }
};
