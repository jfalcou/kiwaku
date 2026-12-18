//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <cstddef>
#include <cstdint>
#include <source_location>

struct report
{
  char const*   condition;
  std::uint32_t line;
  std::size_t   extras;
};

namespace kwk::config
{
  struct overrides
  {
    using size_type     = std::int64_t;
    using index_type    = std::int16_t;
    using position_type = std::uint32_t;

    static constexpr std::size_t stack_limit() noexcept { return 64; }

    template<typename... Extra>
    static void
    assertion_failed(char const* condition, std::source_location location, Extra const&...)
    {
      throw report {condition, location.line(), sizeof...(Extra)};
    }
  };
}
