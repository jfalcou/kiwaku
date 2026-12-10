//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <source_location>

#define KIWAKU_ASSUME(COND, ...) KIWAKU_ASSERT(COND __VA_OPT__(, ) __VA_ARGS__)

namespace kwk::config
{
  struct overrides
  {
    static void assertion_failed(char const* condition, std::source_location) { throw condition; }

    static void assertion_failed(char const*, std::source_location, char const* message)
    {
      throw message;
    }
  };
}
