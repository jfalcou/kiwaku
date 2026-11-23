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
    @brief Compile-time constant wrapper

    A compile-time constant wrapper that adds to `std::integral_constant`:
    - A user-friendly output operator that prints the value in quotes to indicate it's a
      compile-time constant.
    - Unary plus and minus operators to allow for easy negation and identity of constants, with
      proper handling of unsigned types to avoid underflow issues.
    - Binary arithmetic operators (`+`, `-`, `*`, `/`, `%`) that allow for compile-time arithmetic
      between constants, with results automatically clamped to the appropriate type to prevent
      overflow or underflow.

    @tparam N the compile-time value, stored clamped to the smallest integer type that holds it.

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
      @brief Unary minus operator that negates the constant value.

      @return the negated constant.
    **/
    //================================================================================================================
    KWK_ABI constexpr auto operator-() const noexcept
    {
      if constexpr(std::is_unsigned_v<decltype(N)>)
        return constant<-static_cast<std::int64_t>(N)> {};
      else return constant<-N> {};
    }

    //================================================================================================================
    /**
      @brief Unary plus operator that returns the constant value unchanged.

      @return a copy of the constant.
    **/
    //================================================================================================================
    KWK_ABI constexpr auto                         operator+() const noexcept { return *this; }

    //================================================================================================================
    /**
      @brief Binary addition operator that computes the sum of two constants at compile time.
    **/
    //================================================================================================================
    template<auto M> KWK_ABI friend constexpr auto operator+(constant, constant<M>) noexcept
    {
      return constant<value + constant<M>::value> {};
    }

    //================================================================================================================
    /**
      @brief Binary subtraction operator that computes the difference of two constants at compile
      time.
    **/
    //================================================================================================================
    template<auto M> KWK_ABI friend constexpr auto operator-(constant, constant<M>) noexcept
    {
      return constant<value - constant<M>::value> {};
    }

    //================================================================================================================
    /**
      @brief Binary multiplication operator that computes the product of two constants at compile
      time.
    **/
    //================================================================================================================
    template<auto M> KWK_ABI friend constexpr auto operator*(constant, constant<M>) noexcept
    {
      return constant<value * constant<M>::value> {};
    }

    //================================================================================================================
    /**
      @brief Binary division operator that computes the quotient of two constants at compile time.
    **/
    //================================================================================================================
    template<auto M> KWK_ABI friend constexpr auto operator/(constant, constant<M>) noexcept
    {
      return constant<value / constant<M>::value> {};
    }

    //================================================================================================================
    /**
      @brief Binary remainder operator that computes the modulo of two constants at compile time.
    **/
    //================================================================================================================
    template<auto M> KWK_ABI friend constexpr auto operator%(constant, constant<M>) noexcept
    {
      return constant<value % constant<M>::value> {};
    }

    //================================================================================================================
    /**
      @brief Equality operator that compares the values of two constants at compile time.
    **/
    //================================================================================================================
    template<auto M> friend constexpr bool operator==(constant, constant<M>) noexcept
    {
      return std::cmp_equal(value, constant<M>::value);
    }

    //================================================================================================================
    /**
      @brief Comparison operator that orders two constants by value at compile time.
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
    @brief Provides a short-cut to define a compile-time constant value from a literal integer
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

      The underlying type is computed from the actual value to be the smallest fitting type.
      This means, for example, that `123_c` is an instance of `kwk::constant<123>`.

      @return the compile-time constant.
      @related kwk::constant
    **/
    //====================================================================================================================
    template<char... c> KWK_ABI constexpr auto operator""_c() noexcept
    {
      return fixed<__::b10<c...>()>;
    }
  }
}
