//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/configuration.hpp>

namespace kwk
{
  //====================================================================================================================
  /**
    @class constant
    @ingroup numeric-utility
    @brief Compile-time integer constant, with arithmetic and comparison operators

    The class is empty. Its static member `value` is `N` converted to the smallest integer type
    that contains it, and `value_type` names that type. The type is unsigned unless `N` is
    negative:

    | Value | `value_type` |
    |-------|--------------|
    | 0 to 255 | `std::uint8_t` |
    | 256 to 65535 | `std::uint16_t` |
    | 65536 to \f$2^{32} - 1\f$ | `std::uint32_t` |
    | above | `std::uint64_t` |
    | -128 to -1 | `std::int8_t` |
    | -32768 to -129 | `std::int16_t` |
    | \f$-2^{31}\f$ to -32769 | `std::int32_t` |
    | below | `std::int64_t` |

    A constant converts implicitly to `value_type`, and `operator()` returns `value`. `operator<<`
    writes the value between single quotes, as in `'5'`.

    The arithmetic operators are the unary `-` and the binary `+`, `-`, `*`, `/`, and `%` between
    two constants. They convert each operand to `std::ptrdiff_t`, compute in that type, and return
    the result as a constant. The constant's type depends on the value alone: `200_c + 100_c`
    has a `value` of type `std::uint16_t`, and `10_c - 20_c` of type `std::int8_t`. An operand
    out of the range of `std::ptrdiff_t`, such as the first one of `18446744073709551615_c + 1_c`,
    fails a `static_assert`. With an integer `n`, `2_c * n` converts the constant to `value_type`
    and returns a run-time integer, since no operator mixes a constant with an integer.

    `==` and `<=>` compare through `std::cmp_equal`, `std::cmp_less`, and `std::cmp_greater`, so
    `-1_c` is less than every unsigned constant.

    @tparam N the constant's value.

    ## Example:
    @include doc/numeric.cpp
  **/
  //====================================================================================================================
  template<auto N> struct constant
  {
    static constexpr auto value = __::clamp<N>();
    using value_type            = decltype(value);

    constexpr            operator value_type() const noexcept { return value; }

    constexpr value_type operator()() const noexcept { return value; }

    template<typename C, typename Ct>
    friend auto& operator<<(std::basic_ostream<C, Ct>& os, constant)
    {
      return os << '\'' << +value << '\'';
    }

    //================================================================================================================
    /**
      @brief Unary minus : the negated constant.
    **/
    //================================================================================================================
    KIWAKU_ABI constexpr auto operator-() const noexcept
    {
      return constant<-__::operand<value>()> {};
    }

    //================================================================================================================
    /**
      @brief Unary plus : the constant unchanged.
    **/
    //================================================================================================================
    KIWAKU_ABI constexpr auto                         operator+() const noexcept { return *this; }

    //================================================================================================================
    /**
      @brief Binary `+` : the compile-time sum of two constants.
    **/
    //================================================================================================================
    template<auto M> KIWAKU_ABI friend constexpr auto operator+(constant, constant<M>) noexcept
    {
      return constant<__::operand<value>() + __::operand<constant<M>::value>()> {};
    }

    //================================================================================================================
    /**
      @brief Binary `-` : the compile-time difference of two constants.
    **/
    //================================================================================================================
    template<auto M> KIWAKU_ABI friend constexpr auto operator-(constant, constant<M>) noexcept
    {
      return constant<__::operand<value>() - __::operand<constant<M>::value>()> {};
    }

    //================================================================================================================
    /**
      @brief Binary `*` : the compile-time product of two constants.
    **/
    //================================================================================================================
    template<auto M> KIWAKU_ABI friend constexpr auto operator*(constant, constant<M>) noexcept
    {
      return constant<__::operand<value>() * __::operand<constant<M>::value>()> {};
    }

    //================================================================================================================
    /**
      @brief Binary `/` : the compile-time quotient of two constants.
    **/
    //================================================================================================================
    template<auto M> KIWAKU_ABI friend constexpr auto operator/(constant, constant<M>) noexcept
    {
      return constant<__::operand<value>() / __::operand<constant<M>::value>()> {};
    }

    //================================================================================================================
    /**
      @brief Binary `%` : the compile-time remainder of two constants.
    **/
    //================================================================================================================
    template<auto M> KIWAKU_ABI friend constexpr auto operator%(constant, constant<M>) noexcept
    {
      return constant<__::operand<value>() % __::operand<constant<M>::value>()> {};
    }

    //================================================================================================================
    /**
      @brief Equality : the compile-time comparison of two constants.
    **/
    //================================================================================================================
    template<auto M> friend constexpr bool operator==(constant, constant<M>) noexcept
    {
      return std::cmp_equal(value, constant<M>::value);
    }

    //================================================================================================================
    /**
      @brief Three-way ordering : the compile-time comparison of two constants.
    **/
    //================================================================================================================
    template<auto M>
    friend constexpr std::strong_ordering operator<=>(constant, constant<M>) noexcept
    {
      if constexpr(std::cmp_less(value, constant<M>::value)) return std::strong_ordering::less;
      else if constexpr(std::cmp_greater(value, constant<M>::value))
        return std::strong_ordering::greater;
      else return std::strong_ordering::equal;
    }
  };

  //====================================================================================================================
  /**
    @ingroup numeric-utility
    @brief Short-cut for a compile-time constant from a literal integer
    @related constant

    @tparam N the compile-time value.
  **/
  //====================================================================================================================
  template<auto N> inline constexpr auto fixed = constant<N> {};

  inline namespace literals
  {
    //====================================================================================================================
    /**
      @ingroup numeric-utility
      @brief User-defined literal suffix for a compile-time constant

      `123_c` is `kwk::fixed<123>`, where 123 is the `std::uint64_t` value of the literal.
      `kwk::fixed<123>` is an object of `kwk::constant<123>`. The literal takes digit separators
      and the prefixes of a hexadecimal, binary, or octal literal, so `2'000_c` is
      `kwk::fixed<2000>` and `0x10_c` is `kwk::fixed<16>`. A literal that does not fit in
      `std::uint64_t` does not compile.

      @return the compile-time constant.
      @related kwk::constant
    **/
    //====================================================================================================================
    template<char... c> KIWAKU_ABI constexpr auto operator""_c() noexcept
    {
      return fixed<__::literal_value<c...>()>;
    }
  }
}
