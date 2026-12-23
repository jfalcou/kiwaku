//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

#include <array>
#include <cstddef>
#include <utility>

using namespace kwk::literals;

namespace
{
  auto numbers()
  {
    std::array<int, 16> ref {};
    for(std::size_t k = 0; k != 16; ++k) ref[ k ] = static_cast<int>(k);
    return ref;
  }

  template<typename View, typename Table>
  std::size_t misplaced(View& v, Table& t, int row, int rows, int col, int cols)
  {
    std::size_t count = 0;
    for(int i = 0; i < 2; ++i)
      for(int j = 0; j < 2; ++j) count += &v[ i, j ] != &t[ row + i * rows, col + j * cols ];
    return count;
  }
}

TTS_CASE("Curve : a slice of a Morton table reads the slots of the curve of the table")
{
  auto ref = numbers();
  auto t   = kwk::table(kwk::source = ref, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);

  auto v   = t[ kwk::slicer {0, 1, 1}, kwk::slicer {1, 4, 1} ];
  TTS_EQUAL(v->size(), 3);
  TTS_EXPECT((&v[ 0, 0 ] == &t[ 0, 1 ]));
  TTS_EQUAL((&v[ 0, 1 ] - &v[ 0, 0 ]), 3);
  TTS_EQUAL((&v[ 0, 2 ] - &v[ 0, 0 ]), 4);
  TTS_EQUAL((v[ 0, 2 ]), (t[ 0, 3 ]));

  v[ 0, 1 ] = 42;
  TTS_EQUAL((t[ 0, 2 ]), 42);
};

TTS_CASE("Curve : a slice of a Morton table keeps its step along each axis")
{
  auto ref = numbers();
  auto t   = kwk::table(kwk::source = ref, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);

  auto v   = t[ kwk::slicer {1, 4, 2}, kwk::slicer {0, 4, 3} ];
  TTS_EQUAL(v->size(), 4);
  TTS_EQUAL(misplaced(v, t, 1, 2, 0, 3), std::size_t {0});
};

TTS_CASE("Curve : a slice of a slice has its place in the table")
{
  auto ref   = numbers();
  auto t     = kwk::table(kwk::source = ref, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);

  auto outer = t[ kwk::slicer {0, 4, 1}, kwk::slicer {1, 4, 1} ];
  auto inner = outer[ kwk::slicer {1, 4, 2}, kwk::slicer {1, 3, 1} ];
  TTS_EQUAL(inner->size(), 4);
  TTS_EQUAL(misplaced(inner, t, 1, 2, 2, 1), std::size_t {0});
};

TTS_CASE("Curve : a slice of a table of run-time extents reads the curve of the table")
{
  auto ref = numbers();
  auto t   = kwk::table(kwk::source = ref, kwk::shape {4, 4}, kwk::traversal = kwk::morton);

  auto v   = t[ kwk::slicer {2, 4, 1}, kwk::slicer {1, 3, 1} ];
  TTS_EQUAL(v->size(), 4);
  TTS_EQUAL(misplaced(v, t, 2, 1, 1, 1), std::size_t {0});
};

TTS_CASE("Curve : a slice of a Hilbert table reads the slots of the curve of the table")
{
  auto ref = numbers();
  auto t   = kwk::table(kwk::source = ref, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::hilbert);

  auto v   = t[ kwk::slicer {1, 3, 1}, kwk::slicer {2, 4, 1} ];
  TTS_EQUAL(v->size(), 4);
  TTS_EQUAL(misplaced(v, t, 1, 1, 2, 1), std::size_t {0});
};

TTS_CASE("Curve : a view of a slice keeps the place of the slice")
{
  auto ref = numbers();
  auto t   = kwk::table(kwk::source = ref, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);

  auto s   = t[ kwk::slicer {2, 4, 1}, kwk::slicer {1, 3, 1} ];
  auto v   = kwk::view(kwk::source = s);
  TTS_EQUAL(misplaced(v, t, 2, 1, 1, 1), std::size_t {0});
};

TTS_CASE("Curve : an index beside a slicer selects one row of the curve")
{
  auto ref = numbers();
  auto t   = kwk::table(kwk::source = ref, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);

  auto v   = t[ 2, kwk::slicer {1, 4, 1} ];
  TTS_EQUAL(v->size(), 3);
  TTS_EXPECT((&v[ 0, 0 ] == &t[ 2, 1 ]));
  TTS_EXPECT((&v[ 0, 2 ] == &t[ 2, 3 ]));
};

TTS_CASE("Curve : a slice of negative step reads the rows of the table backward")
{
  auto ref = numbers();
  auto t   = kwk::table(kwk::source = ref, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);

  auto v   = t[ kwk::slicer {3, 0, -1}, kwk::slicer {0, 4, 1} ];
  TTS_EQUAL(v->size(), 12);
  TTS_EXPECT((&v[ 0, 0 ] == &t[ 3, 0 ]));
  TTS_EXPECT((&v[ 2, 3 ] == &t[ 1, 3 ]));
};

TTS_CASE("Curve : the place of a slice by constants takes no storage")
{
  auto ref = numbers();
  auto t   = kwk::table(kwk::source = ref, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);
  using index_t = kwk::config::index_type;

  auto fixed    = t[ kwk::slicer {2_c, 4_c, 1_c}, kwk::slicer {1_c, 3_c, 1_c} ];
  TTS_CONSTEXPR_EQUAL(std::is_empty_v<std::remove_cvref_t<decltype(fixed->placement())>>, true);
  TTS_EQUAL(misplaced(fixed, t, 2, 1, 1, 1), std::size_t {0});

  auto inner = fixed[ kwk::slicer {0_c, 2_c, 1_c}, kwk::slicer {0_c, 2_c, 1_c} ];
  TTS_CONSTEXPR_EQUAL(std::is_empty_v<std::remove_cvref_t<decltype(inner->placement())>>, true);
  TTS_EQUAL(misplaced(inner, t, 2, 1, 1, 1), std::size_t {0});

  auto mixed = t[ kwk::slicer {2_c, 4_c, 1_c}, kwk::slicer {1, 3, 1} ];
  TTS_EQUAL(sizeof(mixed->placement()), 2 * sizeof(index_t));
  TTS_EQUAL(misplaced(mixed, t, 2, 1, 1, 1), std::size_t {0});

  auto dynamic = t[ kwk::slicer {2, 4, 1}, kwk::slicer {1, 3, 1} ];
  TTS_EQUAL(sizeof(dynamic->placement()), 4 * sizeof(index_t));
};

TTS_CASE("A curve slice's placement stores a negative step as a negative number")
{
  auto ref     = numbers();
  auto t       = kwk::table(kwk::source = ref, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);

  auto fixed   = t[ kwk::slicer {3_c, 0_c, kwk::fixed<-1>}, kwk::slicer {0_c, 4_c, 1_c} ];
  auto dynamic = t[ kwk::slicer {3, 0, -1}, kwk::slicer {0, 4, 1} ];

  TTS_EXPECT(fixed->placement().template step<0>() < 0);
  TTS_EXPECT(dynamic->placement().template step<0>() < 0);
  TTS_TYPE_IS(decltype(dynamic->placement().template step<0>()), kwk::config::index_type);
  TTS_EXPECT((&dynamic[ 2, 3 ] == &t[ 1, 3 ]));
};

TTS_CASE("Curve : a slice of a nested shape has one step per flat axis")
{
  auto        ref   = numbers();
  auto        t     = kwk::table(kwk::source = ref,
                                 kwk::of_shape =
                                     kwk::shape {
                                         4_c, kwk::shape {2_c, 2_c}
  },
                                 kwk::traversal = kwk::morton);

  auto        v     = t[ kwk::slicer {1, 3, 1}, kwk::slicer {kwk::_, kwk::_, 1_c} ];
  std::size_t count = 0;
  for(int i = 0; i < 2; ++i)
    for(int j = 0; j < 2; ++j)
      for(int k = 0; k < 2; ++k) count += &v[ i, j, k ] != &t[ 1 + i, j, k ];
  TTS_EQUAL(v->size(), 8);
  TTS_EQUAL(count, std::size_t {0});
};

TTS_CASE("Curve : a view with its own shape reads the curve of that shape")
{
  auto        ref = numbers();
  auto        t   = kwk::table(kwk::source = ref, kwk::shape {4, 4}, kwk::traversal = kwk::morton);

  auto        row = kwk::view(kwk::source = t, kwk::of_shape = kwk::shape {1, 16});
  std::size_t count = 0;
  for(int j = 0; j < 16; ++j) count += row[ 0, j ] != j;
  TTS_EQUAL(count, std::size_t {0});

  auto fixed = kwk::table(kwk::source = ref, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);
  auto line  = kwk::view(
      kwk::source = fixed, kwk::of_shape = kwk::shape {16_c}, kwk::of_stride = kwk::stride {1_c});
  for(int j = 0; j < 16; ++j) count += line[ j ] != j;
  TTS_EQUAL(count, std::size_t {0});
};

TTS_CASE("Curve : a table read along a curve stores its extents once")
{
  auto ref    = numbers();
  auto affine = kwk::table(kwk::source = ref, kwk::shape {4, 4});
  auto morton = kwk::table(kwk::source = ref, kwk::shape {4, 4}, kwk::traversal = kwk::morton);
  TTS_EQUAL(sizeof(morton), sizeof(affine));
};

TTS_CASE("Curve : a slice needs a table that outlives it and that no finder addresses")
{
  auto                ref  = numbers();
  std::array<int, 16> keys = numbers();
  auto t     = kwk::table(kwk::source = ref, kwk::shape {4_c, 4_c}, kwk::traversal = kwk::morton);
  auto keyed = kwk::table(kwk::source    = ref,
                          kwk::of_shape  = kwk::shape {16_c},
                          kwk::finder    = kwk::associative(keys, std::size_t {0}),
                          kwk::traversal = kwk::morton);

  auto half  = kwk::slicer {0, 2, 1};
  auto back  = kwk::slicer {kwk::_, kwk::_, -1};

  TTS_EXPECT_COMPILES(t, half, { (t[ half, half ]); });
  TTS_EXPECT_NOT_COMPILES(t, half, { (std::move(t)[ half, half ]); });
  TTS_EXPECT_NOT_COMPILES(keyed, back, { keyed[ back ]; });
};
