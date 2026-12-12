//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>
#include "../iteration_check.hpp"
#include <vector>

//==================================================================================================
// Iteration and fill over uniform (scalar-kind) tables : `kwk::__::for_each` visits every cell
// exactly once in the documented leaf order (flat and tiled shapes), and `kwk::fill` populates
//==================================================================================================

TTS_CASE("Scalar iteration : for_each flat 1D/2D/3D tables visit every cell once")
{
  using namespace kwk::literals;

  // Cells hold their own flat index (0..N-1), so coverage of value k proves cell k was visited.
  std::vector<int> v7(7);
  for(std::size_t k = 0; k < v7.size(); ++k) v7[ k ] = static_cast<int>(k);
  std::vector<int> v6(6);
  for(std::size_t k = 0; k < v6.size(); ++k) v6[ k ] = static_cast<int>(k);
  std::vector<int> v24(24);
  for(std::size_t k = 0; k < v24.size(); ++k) v24[ k ] = static_cast<int>(k);

  auto a = kwk::table(kwk::source = v7, kwk::shape {7_c});
  auto b = kwk::table(kwk::source = v6, kwk::shape {2_c, 3_c});
  auto c = kwk::table(kwk::source = v24, kwk::shape {2_c, 3_c, 4_c});

  check_for_each_once(a);
  check_for_each_once(b);
  check_for_each_once(c);
};

TTS_CASE("Scalar iteration : for_each tiled tables visit every leaf once")
{
  using namespace kwk::literals;

  // 1D grid of 2x2 tiles.
  std::vector<int> g1(12);
  for(std::size_t k = 0; k < g1.size(); ++k) g1[ k ] = static_cast<int>(k);
  auto t1 = kwk::table(kwk::source = g1,
                       kwk::shape {
                           3_c, kwk::shape {2_c, 2_c}
  });
  check_for_each_once(t1);

  // 2D grid of 2x2 tiles.
  std::vector<int> g2(16);
  for(std::size_t k = 0; k < g2.size(); ++k) g2[ k ] = static_cast<int>(k);
  auto t2 = kwk::table(kwk::source = g2,
                       kwk::shape {
                           kwk::shape {2_c, 2_c},
                            kwk::shape {2_c, 2_c}
  });
  check_for_each_once(t2);
};

TTS_CASE("Scalar fill : kwk::fill over a tiled owning table (tiled for_each path)")
{
  using namespace kwk::literals;

  std::vector<int> src(12, 0);
  auto             g = kwk::table(kwk::source = src,
                                  kwk::shape {
                                      3_c, kwk::shape {2_c, 2_c}
  });

  kwk::fill(g, 42);

  std::size_t count = 0;
  kwk::__::for_each(
      [ & ](auto... idxs)
      {
        TTS_EQUAL(g[ idxs... ], 42);
        ++count;
      },
      g->shape());
  TTS_EQUAL(count, 12u);
};

TTS_CASE("Scalar fill : kwk::fill over a flat owning table")
{
  using namespace kwk::literals;

  std::vector<int> src(6, 0);
  auto             t = kwk::table(kwk::source = src, kwk::shape {2_c, 3_c});

  kwk::fill(t, 7);

  for(int i = 0; i < 2; ++i)
    for(int j = 0; j < 3; ++j) TTS_EQUAL((t[ i, j ]), 7);
};

TTS_CASE("Scalar iteration : for_each is noexcept when the callable is")
{
  using namespace kwk::literals;

  int            n     = 0;
  auto           shp   = kwk::shape {2_c, 3_c};

  constexpr bool quiet = noexcept(kwk::__::for_each([ & ](auto...) noexcept { ++n; }, shp));
  constexpr bool empty = noexcept(kwk::__::for_each([](auto...) noexcept {}, shp));
  constexpr bool loud  = noexcept(kwk::__::for_each([ & ](auto...) { ++n; }, shp));

  kwk::__::for_each([](auto...) noexcept {}, shp);

  TTS_EXPECT(quiet);
  TTS_EXPECT(empty);
  TTS_EXPECT_NOT(loud);
};
