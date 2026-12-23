//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/traits.hpp>
#include <kiwaku/concepts.hpp>

#include <algorithm>
#include <concepts>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace kwk
{
  namespace __
  {
    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Converts a value to the signed 64-bit domain, clamped to a quarter of it

      The result is between `-INT64_MAX / 4` and `INT64_MAX / 4`. The end of a run whose bounds and
      step are such values is in the domain. A slicer's bounds and step, and a dimension's extent,
      are converted with it before a run is computed, whatever their integer types.

      @param v the value, or a compile-time constant of that value.
      @return the clamped value.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp to_int64
    **/
    //================================================================================================================
    template<typename T> constexpr std::int64_t to_int64(T v) noexcept
    {
      constexpr std::int64_t top = std::numeric_limits<std::int64_t>::max() / 4;
      if constexpr(kwk::concepts::static_constant<T>)
        return to_int64(static_cast<typename T::value_type>(v));
      else if constexpr(std::unsigned_integral<T>)
        return static_cast<std::int64_t>(
            std::min<std::uintmax_t>(v, static_cast<std::uintmax_t>(top)));
      else return std::clamp(static_cast<std::int64_t>(v), -top, top);
    }

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Converts an unsigned operand of extremum arithmetic to the signed 64-bit domain

      A run-time unsigned value is converted by `to_int64`, a compile-time constant of unsigned type
      becomes the `kwk::constant` of its value, and any other operand is returned unchanged. The
      operators `+` and `-` between a `kwk::extremum` and a value apply this conversion to the
      offset and to the value, so `kwk::end - i` has a negative offset for an unsigned `i`, whereas
      unsigned arithmetic would wrap around.

      @param v the operand.
      @return the converted operand.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp signed_operand
    **/
    //================================================================================================================
    template<typename T> constexpr auto signed_operand(T v) noexcept
    {
      if constexpr(std::unsigned_integral<T>) return to_int64(v);
      else if constexpr(kwk::concepts::static_constant<T>)
        if constexpr(std::unsigned_integral<typename T::value_type>) return fixed<to_int64(T {})>;
        else return v;
      else return v;
    }

    // One cross-product term, in the signed common type : an unsigned term must not promote a
    // signed `extremum` offset (sign-wrap).
    template<typename A, typename B> constexpr auto extremum_product(A a, B b) noexcept
    {
      using t = std::common_type_t<A, B>;
      if constexpr(std::integral<t>)
      {
        using s = std::make_signed_t<t>;
        return static_cast<s>(a) * static_cast<s>(b);
      }
      else return a * b;
    }
  }

  //====================================================================================================================
  /**
    @class extremum
    @ingroup numeric-utility
    @brief An affine function of an extent, a slicer bound that depends on the extent

    The function is \f$f(n) = (n \cdot \mathrm{factor} + \mathrm{offset}) / \mathrm{divisor}\f$,
    where a `kwk::ratio` gives the factor as numerator and the divisor as denominator. The class
    stores the offset and the ratio in a `kwk::__::compressed_tuple`. `kwk::end` is the identity
    and `kwk::begin` the zero function, and both are empty objects made of constants.
    `operator()` computes the quotient with one C++ integer division, which truncates toward
    zero, while `kwk::__::bound_at` rounds it down to resolve a slicer bound.

    The operators with an integer `v` change the offset and the ratio:

    | Expression | Offset | Ratio |
    |------------|--------|-------|
    | `e + v` | offset plus `v` times the divisor | unchanged |
    | `e - v` | offset minus `v` times the divisor | unchanged |
    | `v - e` | `v` times the divisor minus the offset | negated |
    | `e * v` | offset times `v` | times `v` |
    | `e / v` | unchanged | divided by `v` |

    None of them divides: `((kwk::end / 2) * 2)(5)` returns 5, while a division of 5 by 2 before
    the product gives 4. `(kwk::end - 3u).offset()` returns -3, since `+` and `-` convert an
    unsigned operand to a signed integer by `kwk::__::signed_operand`.

    @tparam Offset the offset type of the mapping.
    @tparam Ratio the `kwk::ratio` type carrying the factor / divisor.

    ## Example:
    @include doc/numeric.cpp
  **/
  //====================================================================================================================
  template<typename Offset, typename Ratio>
  struct extremum : private __::compressed_tuple<Offset, Ratio>
  {
    using parent         = __::compressed_tuple<Offset, Ratio>;

    constexpr extremum() = default;

    constexpr extremum(Offset o, Ratio r)
        : parent {o, r}
    {
    }

    //================================================================================================================
    /**
      @brief The mapping's offset

      @return the offset.
    **/
    //================================================================================================================
    KIWAKU_ABI constexpr auto offset() const noexcept
    {
      return get<0>(static_cast<parent const&>(*this));
    }

    //================================================================================================================
    /**
      @brief The mapping's ratio (factor over divisor)

      @return the ratio.
    **/
    //================================================================================================================
    KIWAKU_ABI constexpr auto ratio() const noexcept
    {
      return get<1>(static_cast<parent const&>(*this));
    }

    //================================================================================================================
    /**
      @brief The ratio's denominator

      @return the denominator.
    **/
    //================================================================================================================
    KIWAKU_ABI constexpr auto divisor() const noexcept { return ratio().denom(); }

    //================================================================================================================
    /**
      @brief The ratio's numerator

      @return the numerator.
    **/
    //================================================================================================================
    KIWAKU_ABI constexpr auto factor() const noexcept { return ratio().num(); }

    //================================================================================================================
    /**
      @brief Applies the affine mapping to an extent `n`

      @param n the extent.
      @return the mapped extent `(n * factor + offset) / divisor`.
    **/
    //================================================================================================================
    KIWAKU_ABI constexpr auto operator()(auto n) const noexcept
    {
      return (n * factor() + offset()) / divisor();
    }

    //================================================================================================================
    /**
      @brief Negates the affine mapping

      @return the extremum `(n * -factor - offset) / divisor`, so `(-(kwk::end - 2))(10)`
              returns -8.
    **/
    //================================================================================================================
    KIWAKU_ABI constexpr auto operator-() const noexcept
    {
      return kwk::extremum {-__::signed_operand(offset()), -ratio()};
    }

    KIWAKU_ABI constexpr auto operator+() const noexcept { return *this; }

    template<typename O, typename R>
    KIWAKU_ABI friend constexpr bool operator==(extremum lhs, extremum<O, R> rhs)
    {
      // Cross-multiply in the signed common type : a mixed signed/unsigned comparison must not
      // promote the signed side.
      return (__::extremum_product(lhs.factor(), rhs.divisor()) ==
              __::extremum_product(rhs.factor(), lhs.divisor())) &&
             (__::extremum_product(lhs.offset(), rhs.divisor()) ==
              __::extremum_product(rhs.offset(), lhs.divisor()));
    }

    template<kwk::concepts::arithmetic_value V>
    KIWAKU_ABI friend constexpr bool operator==(extremum lhs, V v)
    {
      return lhs == kwk::extremum {
                        v, kwk::ratio {fixed<0>, fixed<1>}
      };
    }

    template<typename O, typename R>
    KIWAKU_ABI friend constexpr auto operator<=>(extremum lhs, extremum<O, R> rhs)
    {
      auto const cmp = lhs.ratio() <=> rhs.ratio();
      return cmp != 0 ? cmp
                      : (__::extremum_product(lhs.offset(), rhs.divisor()) <=>
                         __::extremum_product(rhs.offset(), lhs.divisor()));
    }

    template<kwk::concepts::arithmetic_value V>
    KIWAKU_ABI friend constexpr auto operator<=>(extremum lhs, V v)
    {
      return lhs <=> kwk::extremum {
                         v, kwk::ratio {0, fixed<1>}
      };
    }

    //================================================================================================================
    /**
      @brief Writes the affine mapping as a formula of `end`

      The formula has the signs and the parentheses of the computed function:
        - `kwk::end - 2` prints as `end - 2`.
        - `(kwk::end - 2) / 2` prints as `(end - 2) / 2`.
        - `kwk::begin` prints as `0`.

      @param os the output stream.
      @param t the extremum to write.
      @return `os`.
    **/
    //================================================================================================================
    template<typename CharT, typename Traits>
    friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                         extremum                           t)
    {
      auto const factor  = static_cast<std::intmax_t>(t.factor());
      auto const offset  = static_cast<std::intmax_t>(t.offset());
      auto const divisor = static_cast<std::intmax_t>(t.divisor());
      bool const grouped = divisor != 1 && factor != 0 && offset != 0;

      if(grouped) os << '(';
      if(factor == 0) os << offset;
      else
      {
        if(factor != 1) os << factor << " * ";
        os << "end";
        if(offset > 0) os << " + " << offset;
        else if(offset < 0) os << " - " << -offset;
      }
      if(grouped) os << ')';
      if(divisor != 1) os << " / " << divisor;
      return os;
    }
  };

  template<typename O, typename R>
  extremum(O&&, R&&) -> extremum<std::unwrap_ref_decay_t<O>, std::unwrap_ref_decay_t<R>>;

  template<typename O, typename R, kwk::concepts::arithmetic_value V>
  KIWAKU_ABI constexpr auto operator+(extremum<O, R> e, V v) noexcept
  {
    return extremum {__::signed_operand(e.offset()) + __::signed_operand(v) * e.divisor(),
                     e.ratio()};
  }

  template<typename O, typename R, kwk::concepts::arithmetic_value V>
  KIWAKU_ABI constexpr auto operator+(V v, extremum<O, R> e) noexcept
  {
    return e + v;
  }

  template<typename O, typename R, kwk::concepts::arithmetic_value V>
  KIWAKU_ABI constexpr auto operator-(extremum<O, R> e, V v) noexcept
  {
    return extremum {__::signed_operand(e.offset()) - __::signed_operand(v) * e.divisor(),
                     e.ratio()};
  }

  template<typename O, typename R, kwk::concepts::arithmetic_value V>
  KIWAKU_ABI constexpr auto operator-(V v, extremum<O, R> e) noexcept
  {
    return extremum {__::signed_operand(v) * e.divisor() - __::signed_operand(e.offset()),
                     -e.ratio()};
  }

  template<typename O, typename R, kwk::concepts::arithmetic_value V>
  KIWAKU_ABI constexpr auto operator*(extremum<O, R> e, V v) noexcept
  {
    return extremum {e.offset() * v, e.ratio() * v};
  }

  template<typename O, typename R, kwk::concepts::arithmetic_value V>
  KIWAKU_ABI constexpr auto operator*(V v, extremum<O, R> e) noexcept
  {
    return e * v;
  }

  template<typename O, typename R, kwk::concepts::arithmetic_value V>
  KIWAKU_ABI constexpr auto operator/(extremum<O, R> e, V v) noexcept
  {
    return extremum {e.offset(), e.ratio() / v};
  }

  //====================================================================================================================
  /**
    @ingroup numeric-utility
    @brief The extremum that resolves to the extent itself, `end(n) == n`

    The offset is `0_c` and the ratio `1_c / 1_c`, so the object is empty. `kwk::end - i` is the
    index `i` positions before the end, and `kwk::end / d` maps an extent `n` to `n / d`.

    ## Example:
    @include doc/numeric.cpp
  **/
  //====================================================================================================================
  inline constexpr extremum end {
      fixed<0>,
      ratio {fixed<1>, fixed<1>}
  };

  //====================================================================================================================
  /**
    @ingroup numeric-utility
    @brief The extremum that resolves to 0 for every extent, `begin(n) == 0`

    ## Example:
    @include doc/numeric.cpp
  **/
  //====================================================================================================================
  inline constexpr extremum begin {
      fixed<0>,
      ratio {fixed<0>, fixed<1>}
  };
}
