//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#undef NDEBUG

struct user_failure
{
};

#define KIWAKU_ASSERT(COND, ...) ((COND) ? void(0) : throw user_failure {})

#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

TTS_CASE("A KIWAKU_ASSERT defined before the include replaces the library's")
{
  TTS_THROW(KIWAKU_ASSERT(1 + 1 == 3, "[KIWAKU] - ignored"), user_failure);
};

TTS_CASE("KIWAKU_ASSUME calls the KIWAKU_ASSERT of the user without NDEBUG")
{
  TTS_THROW(KIWAKU_ASSUME(1 + 1 == 3), user_failure);
};
