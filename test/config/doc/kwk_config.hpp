//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <cstdint>
#include <source_location>
#include <stdexcept>

namespace kwk::config
{
  struct overrides
  {
    using size_type = std::int64_t;

    static void assertion_failed(char const* condition, std::source_location, auto const&...)
    {
      throw std::logic_error(condition);
    }
  };
}
