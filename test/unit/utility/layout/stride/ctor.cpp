//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

#include <iostream>

TTS_CASE("Stride : construction from scalar, shapes and storage order")
{
  using namespace kwk::literals;

  using kwk::shape;
  using kwk::stride;
  auto s1  = stride {1};
  auto s2  = stride {3, 1_c};
  auto s3  = stride {21, 3, 1_c};

  auto fs1 = stride {1};
  auto fs2 = stride {1_c, 7};
  auto fs3 = stride {1_c, 9, 63};

  auto sp1 = shape {3};
  auto sp2 = shape {7, 3};
  auto sp3 = shape {9, 7, 3};

  TTS_EQUAL(s1, (kwk::to_stride(sp1, kwk::order::row_major)));
  TTS_EQUAL(s2, (kwk::to_stride(sp2, kwk::order::row_major)));
  TTS_EQUAL(s3, (kwk::to_stride(sp3, kwk::order::row_major)));

  TTS_EQUAL(fs1, (kwk::to_stride(sp1, kwk::order::column_major)));
  TTS_EQUAL(fs2, (kwk::to_stride(sp2, kwk::order::column_major)));
  TTS_EQUAL(fs3, (kwk::to_stride(sp3, kwk::order::column_major)));
};

TTS_CASE("Stride : construction follows the static/dynamic mapping (soundness)")
{
  using kwk::stride;

  stride<3> sc {kwk::fixed<3>};
  stride<3> sw {kwk::_};

  TTS_EQUAL(get<0>(sc), 3);
  TTS_EQUAL(get<0>(sw), 3); // wildcard defers to the static extent

  kwk::constant<3> c3;
  kwk::constant<5> c5;
  kwk::wildcard_t  w;
  int              four = 4;

  TTS_EXPECT_COMPILES(c3, { stride<3> {c3}; });
  TTS_EXPECT_COMPILES(w, { stride<3> {w}; });

  TTS_EXPECT_NOT_COMPILES(four, { stride<3> {four}; });
  TTS_EXPECT_NOT_COMPILES(c5, { stride<3> {c5}; });
};

TTS_CASE("A default-constructed kwk::stride has run-time steps of 0")
{
  constexpr kwk::stride<kwk::_, 1> s;

  TTS_CONSTEXPR_EQUAL(get<0>(s), 0);
  TTS_CONSTEXPR_EQUAL(get<1>(s), 1);
};
