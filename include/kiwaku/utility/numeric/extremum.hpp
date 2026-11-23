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

namespace kwk
{
  namespace __
  {
    // One cross-product term of an `extremum` comparison, computed in the SIGNED common type of
    // the two (possibly constant-wrapped) operands : an unsigned term (e.g. a `std::size_t`
    // extent) must never promote a signed `extremum` offset into the unsigned domain, or the
    // comparison against a negated offset would sign-wrap. Floats fall back to a direct
    // multiplication.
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

    An `extremum` is the affine mapping `f(n) = (n * factor + offset) / divisor`, where the
    `factor` / `divisor` are the numerator / denominator of a `kwk::ratio`. It describes a
    position *relative to an extent* rather than as a concrete index : `kwk::end` is the
    identity mapping (factor 1, divisor 1, offset 0), `kwk::begin` the zero mapping, and
    `kwk::end - i` is "i before the end". The mapping is applied with `operator()` and
    composes with the arithmetic operators (add / subtract a scalar adjusts the offset,
    multiply / divide a scalar scales the ratio).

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
    KWK_ABI constexpr auto offset() const noexcept
    {
      return get<0>(static_cast<parent const&>(*this));
    }

    //================================================================================================================
    /**
      @brief The mapping's ratio (factor over divisor)

      @return the ratio.
    **/
    //================================================================================================================
    KWK_ABI constexpr auto ratio() const noexcept
    {
      return get<1>(static_cast<parent const&>(*this));
    }

    //================================================================================================================
    /**
      @brief The ratio's denominator

      @return the denominator.
    **/
    //================================================================================================================
    KWK_ABI constexpr auto divisor() const noexcept { return ratio().denom(); }

    //================================================================================================================
    /**
      @brief The ratio's numerator

      @return the numerator.
    **/
    //================================================================================================================
    KWK_ABI constexpr auto factor() const noexcept { return ratio().num(); }

    //================================================================================================================
    /**
      @brief Applies the affine mapping to an extent `n`

      @param n the extent.
      @return the mapped extent `(n * factor + offset) / divisor`.
    **/
    //================================================================================================================
    KWK_ABI constexpr auto operator()(auto n) const noexcept
    {
      return (n * factor() + offset()) / divisor();
    }

    KWK_ABI constexpr auto operator-() const noexcept { return kwk::extremum {offset(), -ratio()}; }

    KWK_ABI constexpr auto operator+() const noexcept { return *this; }

    template<typename O, typename R>
    KWK_ABI friend constexpr bool operator==(extremum lhs, extremum<O, R> rhs)
    {
      // Cross-multiply in the SIGNED common type of the two terms : a mixed signed/unsigned
      // comparison (a `size_t` extent against a signed extremum offset) must not promote the
      // signed side into the unsigned domain.
      return (__::extremum_product(lhs.factor(), rhs.divisor()) ==
              __::extremum_product(rhs.factor(), lhs.divisor())) &&
             (__::extremum_product(lhs.offset(), rhs.divisor()) ==
              __::extremum_product(rhs.offset(), lhs.divisor()));
    }

    template<kwk::concepts::arithmetic_value V>
    KWK_ABI friend constexpr bool operator==(extremum lhs, V v)
    {
      return lhs == kwk::extremum {
                        v, kwk::ratio {fixed<0>, fixed<1>}
      };
    }

    template<typename O, typename R>
    KWK_ABI friend constexpr auto operator<=>(extremum lhs, extremum<O, R> rhs)
    {
      auto const cmp = lhs.ratio() <=> rhs.ratio();
      return cmp != 0 ? cmp
                      : (__::extremum_product(lhs.offset(), rhs.divisor()) <=>
                         __::extremum_product(rhs.offset(), lhs.divisor()));
    }

    template<kwk::concepts::arithmetic_value V>
    KWK_ABI friend constexpr auto operator<=>(extremum lhs, V v)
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
  KWK_ABI constexpr auto operator+(extremum<O, R> e, V v) noexcept
  {
    return extremum {e.offset() + v * e.divisor(), e.ratio()};
  }

  template<typename O, typename R, kwk::concepts::arithmetic_value V>
  KWK_ABI constexpr auto operator+(V v, extremum<O, R> e) noexcept
  {
    return e + v;
  }

  template<typename O, typename R, kwk::concepts::arithmetic_value V>
  KWK_ABI constexpr auto operator-(extremum<O, R> e, V v) noexcept
  {
    return extremum {e.offset() - v * e.divisor(), e.ratio()};
  }

  template<typename O, typename R, kwk::concepts::arithmetic_value V>
  KWK_ABI constexpr auto operator-(V v, extremum<O, R> e) noexcept
  {
    return extremum {v * e.divisor() - e.offset(), -e.ratio()};
  }

  template<typename O, typename R, kwk::concepts::arithmetic_value V>
  KWK_ABI constexpr auto operator*(extremum<O, R> e, V v) noexcept
  {
    return extremum {e.offset() * v, e.ratio() * v};
  }

  template<typename O, typename R, kwk::concepts::arithmetic_value V>
  KWK_ABI constexpr auto operator*(V v, extremum<O, R> e) noexcept
  {
    return e * v;
  }

  template<typename O, typename R, kwk::concepts::arithmetic_value V>
  KWK_ABI constexpr auto operator/(extremum<O, R> e, V v) noexcept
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
