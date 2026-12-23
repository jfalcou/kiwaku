//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

TTS_CASE("Table : initializer-list source traits (compile-time)")
{
  // Compile-time traits of the initializer-list source mechanism.
  TTS_CONSTEXPR_EQUAL(kwk::__::il_rank_v<int>, 0u);
  TTS_CONSTEXPR_EQUAL(kwk::__::il_rank_v<std::initializer_list<int>>, 1u);
  TTS_CONSTEXPR_EQUAL(kwk::__::il_rank_v<std::initializer_list<std::initializer_list<int>>>, 2u);
  TTS_TYPE_IS((kwk::__::il_element_t<std::initializer_list<std::initializer_list<int>>>), (int));
  TTS_CONSTEXPR_EQUAL(kwk::__::il_zero_shape<2>().ndim, 2);
};

TTS_CASE("Table : flat initializer list builds a 1D owning table")
{
  using namespace kwk::literals;

  int const ref[ 5 ] = {1, 2, 3, 4, 5};
  auto      t        = kwk::table({1, 2, 3, 4, 5});

  TTS_EQUAL(t.ndim, 1);
  TTS_EQUAL(t->size(), 5);
  TTS_EQUAL(t->shape(), kwk::shape {5});
  TTS_EQUAL(t->kind(), (kwk::as<int>()));

  for(std::size_t i = 0; i < 5; ++i) TTS_EQUAL(t[ i ], ref[ i ]);

  // The table owns its data : writing through it is allowed.
  TTS_EXPECT_COMPILES(t, { t[ 0 ] = 42; });
};

TTS_CASE("Table : initializer list mixes with other settings")
{
  using namespace kwk::literals;

  // A nested list together with a kwk::shape setting that literally matches its as-written shape
  // (an explicit shape must match the list's overall shape — a flat list cannot be reshaped).
  auto r = kwk::table(
      {
          {1, 2, 3},
          {4, 5, 6}
  },
      kwk::shape {2_c, 3_c});
  TTS_EQUAL(r.ndim, 2);
  TTS_EQUAL(r->shape(), (kwk::shape {2_c, 3_c}));
  int const ref[ 6 ] = {1, 2, 3, 4, 5, 6};
  for(std::size_t i = 0; i < 2; ++i)
    for(std::size_t j = 0; j < 3; ++j) TTS_EQUAL((r[ i, j ]), ref[ i * 3 + j ]);
};

TTS_CASE("Table : a nested initializer list builds an N-D table")
{
    // 2D
    {auto t = kwk::table({{1, 2, 3}, {4, 5, 6}});
TTS_EQUAL(t.ndim, 2);
TTS_EQUAL(t->shape(), (kwk::shape {2, 3}));
TTS_EQUAL(t->size(), 6);
int const ref[ 2 ][ 3 ] = {
    {1, 2, 3},
    {4, 5, 6}};
for(std::size_t i = 0; i < 2; ++i)
  for(std::size_t j = 0; j < 3; ++j) TTS_EQUAL((t[ i, j ]), ref[ i ][ j ]);
}
}
;

TTS_CASE("Table : ragged initializer list is rejected at runtime")
{
  TTS_THROW(kwk::table({
                {1, 2, 3}, {4, 5}}),
            char const*);
  TTS_THROW(kwk::table({
                {1, 2}, {}}),
            char const*);
};

TTS_CASE("Table : an explicit shape must literally match the initializer list")
{
  using namespace kwk::literals;

  // A flat 6-element list has overall shape {6}; an explicit {2, 3} does not literally match it,
  // so reshaping a flat list through kwk::shape is rejected.
  TTS_THROW(kwk::table({1, 2, 3, 4, 5, 6}, kwk::shape {2_c, 3_c}), char const*);
};

TTS_CASE("Table : a product initializer list fills each SoA fiber (field-major)")
{
  using namespace kwk::literals;
  using K = kumi::tuple<int, int>;

  // The leading axis is the field axis : each inner sub-list is one SoA fiber.
  auto v  = kwk::table(
      {
          {1, 2, 3, 4}, {5, 6, 7, 8}},
      kwk::shape {4_c},
      kwk::as<K>());

  TTS_EQUAL(v.ndim, 1);
  TTS_EQUAL(v->size(), 4);
  TTS_EQUAL(v->kind(), (kwk::as<K>()));

  auto fx = kwk::get<0>(v);
  auto fy = kwk::get<1>(v);
  for(int k = 0; k < 4; ++k)
  {
    TTS_EQUAL(fx[ k ], 1 + k);
    TTS_EQUAL(fy[ k ], 5 + k);
  }
};

TTS_CASE("Table : a gapped product initializer list scatters each field to its strided slot")
{
  using namespace kwk::literals;
  using K = kumi::tuple<int, int>;

  // Gapped stride {3,1} over {2,2} : cosize = 3 + 1 + 1 = 5 for 4 positions.
  auto v  = kwk::table(
      {
          {1, 2, 3, 4}, {5, 6, 7, 8}},
      kwk::shape {2_c, 2_c},
      kwk::as<K>(),
      kwk::of_stride = kwk::stride {3_c, 1_c});

  TTS_EQUAL(v.ndim, 2);
  TTS_EQUAL(v->size(), 4);
  TTS_EQUAL(v->kind(), (kwk::as<K>()));

  auto fx = kwk::get<0>(v);
  auto fy = kwk::get<1>(v);
  for(int i = 0; i < 2; ++i)
    for(int j = 0; j < 2; ++j)
    {
      TTS_EQUAL((fx[ i, j ]), 1 + 2 * i + j);
      TTS_EQUAL((fy[ i, j ]), 5 + 2 * i + j);
    }
};

TTS_CASE("Table : an initializer list can never be a borrowed source")
{
  using namespace kwk::literals;

  // A named (lvalue) list cannot be used as kwk::source : no preprocess_source registration.
  std::initializer_list<int> named = {1, 2, 3};
  TTS_EXPECT_NOT_COMPILES(named, { (void)kwk::table(kwk::source = named, kwk::shape {3_c}); });

  // A kwk::view always borrows : it can never be built over an initializer-list source.
  TTS_EXPECT_NOT_COMPILES(named, { (void)kwk::view(kwk::source = named, kwk::shape {3_c}); });
};

TTS_CASE(
    "kwk::table stores a nested list's element [i][j] at position (i, j) in column-major order")
{
  auto t = kwk::table(
      {
          {1, 2, 3}, {4, 5, 6}},
      kwk::storage_order = kwk::order::column_major);

  int const ref[ 2 ][ 3 ] = {
      {1, 2, 3}, {4, 5, 6}};
  for(std::ptrdiff_t i = 0; i < 2; ++i)
    for(std::ptrdiff_t j = 0; j < 3; ++j) TTS_EQUAL((t[ i, j ]), ref[ i ][ j ]);
};

TTS_CASE("kwk::table builds tables of rank 3 and 4 from a nested list")
{
  auto t3 = kwk::table({
      {{1, 2}, {3, 4}}, {{5, 6}, {7, 8}}});
  auto c3 = kwk::table(
      {
          {{1, 2}, {3, 4}}, {{5, 6}, {7, 8}}},
      kwk::storage_order = kwk::order::column_major);
  auto t4 = kwk::table({
      {{{1, 2}}, {{3, 4}}}, {{{5, 6}}, {{7, 8}}}});

  TTS_EQUAL(t3->shape(), (kwk::shape {2, 2, 2}));
  TTS_EQUAL(t4->shape(), (kwk::shape {2, 2, 1, 2}));
  for(std::ptrdiff_t i = 0; i < 2; ++i)
    for(std::ptrdiff_t j = 0; j < 2; ++j)
      for(std::ptrdiff_t k = 0; k < 2; ++k)
      {
        auto const expected = static_cast<int>(4 * i + 2 * j + k + 1);
        TTS_EQUAL((t3[ i, j, k ]), expected);
        TTS_EQUAL((c3[ i, j, k ]), expected);
        TTS_EQUAL((t4[ i, j, 0, k ]), expected);
      }
};

TTS_CASE("kwk::table builds a 2-D table of records from a list with a level per field")
{
  using K = kumi::tuple<int, int>;

  auto t  = kwk::table(
      {
          {{1, 2, 3}, {4, 5, 6}}, {{7, 8, 9}, {10, 11, 12}}},
      kwk::as<K>());

  TTS_EQUAL(t->shape(), (kwk::shape {2, 3}));
  TTS_EQUAL((t[ 1, 0 ]), (K {4, 10}));
  TTS_EQUAL((t[ 0, 2 ]), (K {3, 9}));
};
