//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#ifndef NDEBUG
#define NDEBUG
#endif
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

TTS_CASE("KIWAKU_ASSUME evaluates nothing under NDEBUG")
{
  int calls = 0;
  TTS_NO_THROW(KIWAKU_ASSUME(++calls == 3));
  TTS_EQUAL(calls, 0);
};

TTS_CASE("KIWAKU_ASSERT reports under NDEBUG")
{
  TTS_THROW(KIWAKU_ASSERT(1 + 1 == 3), report);
};
