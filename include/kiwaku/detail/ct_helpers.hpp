//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <cstddef>
#include <cstdint>
#include <utility>

namespace kwk::__
{
  // Convert a character pack to its base-10 integer value.
  template<char... c> constexpr auto b10()
  {
    std::uint64_t value {0};
    ((value = value * 10 + (c - '0')), ...);
    return value;
  }

  // Convert the compile-time value `Value` to the smallest integer type that contains it : one type
  // per value, whatever the type it is given in.
  template<auto Value> constexpr auto clamp()
  {
    if constexpr(Value < 0)
    {
      if constexpr(Value >= -128) return static_cast<std::int8_t>(Value);
      else if constexpr(Value >= -32768) return static_cast<std::int16_t>(Value);
      else if constexpr(Value >= -2147483648LL) return static_cast<std::int32_t>(Value);
      else return static_cast<std::int64_t>(Value);
    }
    else
    {
      if constexpr(Value <= 255) return static_cast<std::uint8_t>(Value);
      else if constexpr(Value <= 65535) return static_cast<std::uint16_t>(Value);
      else if constexpr(Value <= 4294967295ULL) return static_cast<std::uint32_t>(Value);
      else return static_cast<std::uint64_t>(Value);
    }
  }

  // The compile-time value `Value` as an operand of the arithmetic of constants.
  template<auto Value> consteval std::ptrdiff_t operand()
  {
    static_assert(std::in_range<std::ptrdiff_t>(Value),
                  "[KIWAKU] - a constant operand is out of the range of std::ptrdiff_t");
    return static_cast<std::ptrdiff_t>(Value);
  }
}
