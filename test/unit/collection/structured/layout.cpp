//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
/*
  Structured product-kind matrix in an owning table : per-field `get<I>` fibers, write-through
  aliasing, and `kwk::__::for_each` over a field fiber, under the default SoA (row-major)
  storage order. (The scalar-kind layout breadth, tiled scalar shapes and scalar iteration/fill
  live in test/unit/collection/scalar/.)
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>
#include <kumi/tuple.hpp>
#include "../iteration_check.hpp"
#include <array>
#include <vector>

TTS_CASE("Structured product-kind matrix : get<I> fibers + write-through aliasing")
{
  using namespace kwk::literals;
  using K                  = kumi::tuple<float, double>;

  std::array<float, 6>  xs = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  std::array<double, 6> ys = {10., 20., 30., 40., 50., 60.};

  auto                  m  = kwk::table(
      kwk::source = kumi::tuple {xs.data(), ys.data()}, kwk::shape {2_c, 3_c}, kwk::as<K>());

  TTS_EQUAL(m->ndim, 2);
  TTS_EQUAL(m->size(), 6);

  auto fx = kwk::get<0>(m);
  auto fy = kwk::get<1>(m);
  TTS_EQUAL(fx->ndim, 2);
  TTS_EQUAL(fy->ndim, 2);

  // Full 2-index access through the field fibers.
  TTS_EQUAL((fx[ 1, 2 ]), xs[ 5 ]);
  TTS_EQUAL((fy[ 0, 1 ]), ys[ 1 ]);

  // Write through field 0 : visible via the parent's own field view.
  kwk::get<0>(m)[ 1, 1 ] = 999.f;
  TTS_EQUAL((fx[ 1, 1 ]), 999.f);
  TTS_EQUAL((fy[ 1, 1 ]), ys[ 4 ]); // sibling field untouched
};

TTS_CASE("Structured product-kind field fiber : for_each visits every cell once")
{
  using namespace kwk::literals;
  using K                  = kumi::tuple<int, double>;

  std::array<int, 6>    ai = {0, 1, 2, 3, 4, 5};
  std::array<double, 6> ad = {0., 10., 20., 30., 40., 50.};

  auto                  m  = kwk::table(
      kwk::source = kumi::tuple {ai.data(), ad.data()}, kwk::shape {2_c, 3_c}, kwk::as<K>());

  // Field fiber 0 is an int matrix whose cells hold 0..5 : coverage proves every cell visited once.
  auto f0 = kwk::get<0>(m);
  check_for_each_once(f0);
};

TTS_CASE("Structured product-kind populate : a gapped stride scatters the per-field walk")
{
  using namespace kwk::literals;
  using K                  = kumi::tuple<int, double>;

  std::array<int, 6>    ai = {0, 1, 2, 3, 4, 5};
  std::array<double, 6> ad = {10., 20., 30., 40., 50., 60.};

  // The same gapped embedding as the scalar matrix: position (i, j) reads back the (3*i + j)-th
  // element of each field.
  auto                  m  = kwk::table(kwk::source = kumi::tuple {ai.data(), ad.data()},
                                        kwk::shape {2_c, 3_c},
                                        kwk::as<K>(),
                                        kwk::of_stride = kwk::stride {4_c, 1_c});

  // The reads resolve the position to its strided slot, so a flat copy of the walk would read
  // back the wrong element at (1, 0) (the flat slot 4, element 4, not the scattered element 3) :
  auto                  mi = kwk::get<0>(m);
  auto                  md = kwk::get<1>(m);
  for(int i = 0; i < 2; ++i)
    for(int j = 0; j < 3; ++j)
    {
      TTS_EQUAL((mi[ i, j ]), 3 * i + j);
      TTS_EQUAL((md[ i, j ]), 10. * static_cast<double>(3 * i + j + 1));
    }
};

TTS_CASE("Structured product-kind populate : a gapped stride scatters the list walk")
{
  using namespace kwk::literals;
  using K = kumi::tuple<int, int>;

  // The list's per-field sub-lists walk the record domain; the gapped embedding scatters each
  // field's walk to its strided slots.
  auto m  = kwk::table(
      {
          {1, 2, 3, 4},
          {5, 6, 7, 8}
  },
      kwk::shape {2_c, 2_c},
      kwk::as<K>(),
      kwk::of_stride = kwk::stride {3_c, 1_c});

  auto m0 = kwk::get<0>(m);
  auto m1 = kwk::get<1>(m);
  for(int i = 0; i < 2; ++i)
    for(int j = 0; j < 2; ++j)
    {
      TTS_EQUAL((m0[ i, j ]), 2 * i + j + 1);
      TTS_EQUAL((m1[ i, j ]), 2 * i + j + 5);
    }
};
