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
#include <limits>
#include <utility>

namespace kwk::__
{
  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_layout
    @brief Value of the integer literal that the characters `c` spell

    The literal operators `_c` and `_D` call this function on the characters of their literal.
    The function skips the digit separators and reads the base from the prefix: `0x` or `0X` for
    16, `0b` or `0B` for 2, and a leading `0` for 8. A character that is not a digit of the base,
    such as the `e` of `1e3`, fails a `static_assert`, and so does a literal that does not fit
    in `std::uint64_t`.

    @tparam c the characters of the literal.
    @return the value of the literal.

    ## Example:
    @snippet{trimleft} doc/developer/layout_internals.cpp literal_value
  **/
  //====================================================================================================================
  template<char... c> consteval std::uint64_t literal_value()
  {
    constexpr auto parsed = []
    {
      constexpr char text[] = {c...};
      constexpr auto size   = sizeof...(c);

      struct
      {
        std::uint64_t value = 0;
        bool          fits  = true;
        bool          digit = true;
      } result;

      std::size_t   start = 0;
      std::uint64_t base  = 10;
      if constexpr(size > 1)
      {
        if(text[ 0 ] == '0')
        {
          if(text[ 1 ] == 'x' || text[ 1 ] == 'X') base = 16, start = 2;
          else if(text[ 1 ] == 'b' || text[ 1 ] == 'B') base = 2, start = 2;
          else base = 8, start = 1;
        }
      }

      for(std::size_t i = start; i < size; ++i)
      {
        char const    d     = text[ i ];
        std::uint64_t digit = 0;
        if(d == '\'') continue;
        else if(d >= 'a') digit = static_cast<std::uint64_t>(d - 'a' + 10);
        else if(d >= 'A') digit = static_cast<std::uint64_t>(d - 'A' + 10);
        else if(d >= '0') digit = static_cast<std::uint64_t>(d - '0');
        else digit = base;

        if(digit >= base) result.digit = false;

        if(result.value > (std::numeric_limits<std::uint64_t>::max() - digit) / base)
          result.fits = false;
        result.value = result.value * base + digit;
      }
      return result;
    }();

    static_assert(parsed.digit, "[KIWAKU] - a character of the literal is not a digit of its base");
    static_assert(parsed.fits, "[KIWAKU] - an integer literal does not fit in std::uint64_t");
    return parsed.value;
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
