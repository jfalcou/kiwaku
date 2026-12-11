//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
 */
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

TTS_CASE("memory.copy : element-wise copy across backed views")
{
  float src[ 8 ] = {0, 1, 2, 3, 4, 5, 6, 7};
  float dst[ 8 ] = {};

  auto  vs       = kwk::view(kwk::source = src, kwk::shape {8});
  auto  vd       = kwk::view(kwk::source = dst, kwk::shape {8});

  kwk::copy(vd, vs);

  for(std::ptrdiff_t i = 0; i < 8; ++i) TTS_EQUAL(dst[ i ], src[ i ]);
};

TTS_CASE("memory.copy : a multidimensional shape")
{
  float src[ 12 ] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
  float dst[ 12 ] = {};

  auto  vs        = kwk::view(kwk::source = src, kwk::shape {3, 4});
  auto  vd        = kwk::view(kwk::source = dst, kwk::shape {3, 4});

  kwk::copy(vd, vs);

  for(std::ptrdiff_t i = 0; i < 12; ++i) TTS_EQUAL(dst[ i ], src[ i ]);
};

TTS_CASE("memory.fill : every cell holds the value")
{
  float buf[ 12 ] = {};
  auto  v         = kwk::view(kwk::source = buf, kwk::shape {3, 4});

  kwk::fill(v, 2.5f);

  for(std::ptrdiff_t i = 0; i < 12; ++i) TTS_EQUAL(buf[ i ], 2.5f);
};

TTS_CASE("memory.fill : a based collection fills its region alone")
{
  float buf[ 7 ] = {-1, -1, -1, -1, -1, -1, -1};
  auto  v        = kwk::view(kwk::source = buf + 1, kwk::shape {5_c}, kwk::fortran_index);

  kwk::fill(v, 2.5f);

  TTS_EQUAL(buf[ 0 ], -1.f);
  for(std::ptrdiff_t i = 1; i < 6; ++i) TTS_EQUAL(buf[ i ], 2.5f);
  TTS_EQUAL(buf[ 6 ], -1.f);
};

TTS_CASE("memory.copy : an input of another dynamic shape is refused")
{
  float src[ 6 ] = {};
  float dst[ 6 ] = {};
  auto  vs       = kwk::view(kwk::source = src, kwk::shape {2, 3});
  auto  vd       = kwk::view(kwk::source = dst, kwk::shape {3, 2});

  TTS_THROW(kwk::copy(vd, vs), char const*);
};
