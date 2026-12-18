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
    @brief Compile-time constant wrapper : `std::integral_constant`, plus quotable output,
           unary `+`/`-` and binary arithmetic operators.

    The operators compute in `std::ptrdiff_t`, and the result is stored in the smallest integer type
    that contains it. An operand or a result out of the range of `std::ptrdiff_t` does not compile.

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

      The underlying type is the smallest fitting type : `123_c` is `kwk::constant<123>`.

      @return the compile-time constant.
      @related kwk::constant
    **/
    //====================================================================================================================
    template<char... c> KIWAKU_ABI constexpr auto operator""_c() noexcept
    {
      return fixed<__::b10<c...>()>;
    }
  }
}
