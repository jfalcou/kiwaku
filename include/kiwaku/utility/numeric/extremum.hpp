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
      step are such values is in the domain.

      @param v the value, or a compile-time constant of that value.
      @return the clamped value.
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

    //! @ingroup kiwaku_developer_slicing
    //! @brief Converts an unsigned operand of the arithmetic of an extremum to the signed 64-bit
    //!        domain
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
    @brief An affine position mapping : the `begin` / `end` descriptors.

    The mapping `f(n) = (n * factor + offset) / divisor`; `kwk::end` is identity, `kwk::begin` zero.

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

    KIWAKU_ABI constexpr auto operator-() const noexcept
    {
      return kwk::extremum {offset(), -ratio()};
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

    template<typename CharT, typename Traits>
    friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                         extremum                           t)
    {
      if(t.factor() != 1) os << t.factor() << " * end";
      else os << "end";
      if(t.divisor() != 1) os << '/' << t.divisor();
      if(t.offset() != 0) os << t.offset();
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
    @brief The end descriptor : the identity mapping, `end(n) == n`.

    `kwk::end - i` is "i before the end" and `kwk::end / d` maps an extent `n` to `n / d`.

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
    @brief The begin descriptor : the zero mapping, `begin(n) == 0`.

    ## Example:
    @include doc/numeric.cpp
  **/
  //====================================================================================================================
  inline constexpr extremum begin {
      fixed<0>,
      ratio {fixed<0>, fixed<1>}
  };
}
