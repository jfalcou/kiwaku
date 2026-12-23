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

#include <compare>
#include <concepts>
#include <cstdint>
#include <type_traits>

namespace kwk
{
  namespace __
  {
    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Tests whether a value or a constant is negative

      @param v the value, or a compile-time constant of that value.
      @return `true` when `v` is less than 0.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp is_negative
    **/
    //================================================================================================================
    template<typename T> constexpr bool is_negative(T v) noexcept
    {
      if constexpr(kwk::concepts::static_constant<T>) return is_negative(T::value);
      else if constexpr(std::is_signed_v<T>) return v < 0;
      else return false;
    }

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Multiplies two values in their signed common type

      A run-time unsigned operand would otherwise turn the product of a negative value into a
      large unsigned value, so `kwk::ratio` and `kwk::extremum` compute their cross products with
      this function.

      @param a the left operand.
      @param b the right operand.
      @return the product.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp signed_product
    **/
    //================================================================================================================
    template<typename A, typename B> constexpr auto signed_product(A a, B b) noexcept
    {
      using t = std::common_type_t<A, B>;
      if constexpr(std::integral<t>)
      {
        using s = std::make_signed_t<t>;
        return static_cast<s>(a) * static_cast<s>(b);
      }
      else return a * b;
    }

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Orders two cross products, in reverse when the product of the denominators is negative

      `n1 * d2` and `n2 * d1` order `n1 / d1` and `n2 / d2` when `d1 * d2` is positive, and in
      reverse otherwise.

      @param lhs the cross product of the left operand.
      @param rhs the cross product of the right operand.
      @param reversed whether one denominator is negative.
      @return the order of the two rational numbers.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp signed_order
    **/
    //================================================================================================================
    template<typename L, typename R>
    constexpr std::strong_ordering signed_order(L lhs, R rhs, bool reversed) noexcept
    {
      auto const order = lhs < rhs   ? std::strong_ordering::less
                         : rhs < lhs ? std::strong_ordering::greater
                                     : std::strong_ordering::equal;
      return reversed ? 0 <=> order : order;
    }
  }

  //====================================================================================================================
  /**
    @class ratio
    @ingroup numeric-utility
    @brief A rational number, a numerator over a denominator

    Both `N` and `D` model `kwk::concepts::integral_arithmetic_value`, an integer or a constant.
    The class stores both values in a `kwk::__::compressed_tuple`, so `sizeof(kwk::ratio {1, 2})`
    is `2 * sizeof(int)`, and `kwk::ratio {1_c, 2_c}` is an empty object.

    With \f$r = n_1 / d_1\f$, \f$o = n_2 / d_2\f$, and an integer \f$v\f$, the operators give:

    | Expression | Result |
    |------------|--------|
    | `r + o` | \f$(n_1 d_2 + n_2 d_1) / (d_1 d_2)\f$ |
    | `r - o` | \f$(n_1 d_2 - n_2 d_1) / (d_1 d_2)\f$ |
    | `r * o` | \f$(n_1 n_2) / (d_1 d_2)\f$ |
    | `r / o` | \f$(n_1 d_2) / (d_1 n_2)\f$ |
    | `r + v`, `r - v` | \f$(n_1 \pm v\,d_1) / d_1\f$ |
    | `v - r` | \f$(v\,d_1 - n_1) / d_1\f$ |
    | `r * v`, `r / v` | \f$(n_1 v) / d_1\f$, \f$n_1 / (d_1 v)\f$ |
    | `r == o` | \f$n_1 d_2 = d_1 n_2\f$ |
    | `r <=> o` | the order of \f$n_1 d_2\f$ and \f$d_1 n_2\f$, reversed when \f$d_1 d_2 < 0\f$ |

    No result is reduced: `kwk::ratio {1, 2} - kwk::ratio {1, 4}` has 2 as numerator and 8 as
    denominator, and compares equal to `kwk::ratio {1, 4}`. `==` and `<=>` compare two ratios as
    rational numbers whatever the signs of their denominators: `kwk::ratio {1, -2}` is less
    than 0.

    A constant denominator of 0 does not compile. The behavior is undefined if a run-time
    denominator is 0.

    A default-constructed ratio has the numerator `N {}` and the denominator 1, or the
    denominator `D {}` when `D` is a constant.

    The explicit conversion to an integer type returns the quotient of C++ integer division, which
    truncates toward zero. The conversion to a floating-point type converts the numerator and the
    denominator to that type, then divides them.

    @tparam N the numerator type.
    @tparam D the denominator type.

    ## Example:
    @include doc/numeric.cpp
  **/
  //====================================================================================================================
  template<typename N, typename D> struct ratio : private __::compressed_tuple<N, D>
  {
    using parent = __::compressed_tuple<N, D>;

    constexpr ratio()
        : ratio(N {}, unit_denominator())
    {
    }

    constexpr ratio(N n, D d)
        : parent {n, d}
    {
      if constexpr(kwk::concepts::static_constant<D>)
        static_assert(D::value != 0, "[KIWAKU] - the denominator of a kwk::ratio is 0");
      else KIWAKU_ASSUME(d != 0, "[KIWAKU] - the denominator of a kwk::ratio is 0");
    }

    //================================================================================================================
    /**
      @brief The numerator

      @return the numerator.
    **/
    //================================================================================================================
    KIWAKU_ABI constexpr auto num() const noexcept
    {
      return get<0>(static_cast<parent const&>(*this));
    }

    //================================================================================================================
    /**
      @brief The denominator

      @return the denominator.
    **/
    //================================================================================================================
    KIWAKU_ABI constexpr auto denom() const noexcept
    {
      return get<1>(static_cast<parent const&>(*this));
    }

  private:
    static constexpr D unit_denominator() noexcept
    {
      if constexpr(kwk::concepts::static_constant<D>) return D {};
      else return D {1};
    }

  public:
    template<kwk::concepts::integral_arithmetic_value T>
    KIWAKU_ABI explicit constexpr operator T() const noexcept
    {
      return static_cast<T>(num() / denom());
    }

    template<std::floating_point T> KIWAKU_ABI explicit constexpr operator T() const noexcept
    {
      return static_cast<T>(num()) / static_cast<T>(denom());
    }

    KIWAKU_ABI constexpr auto operator-() const noexcept
    {
      if constexpr(std::unsigned_integral<N>)
        return kwk::ratio {-static_cast<std::intmax_t>(num()), denom()};
      else return kwk::ratio {-num(), denom()};
    }

    KIWAKU_ABI constexpr auto operator+() const noexcept { return *this; }

    template<typename N2, typename D2>
    KIWAKU_ABI friend constexpr auto operator+(ratio r, ratio<N2, D2> o) noexcept
    {
      return kwk::ratio {r.num() * o.denom() + o.num() * r.denom(), r.denom() * o.denom()};
    }

    template<typename N2, typename D2>
    KIWAKU_ABI friend constexpr auto operator-(ratio r, ratio<N2, D2> o) noexcept
    {
      return kwk::ratio {r.num() * o.denom() - o.num() * r.denom(), r.denom() * o.denom()};
    }

    template<typename N2, typename D2>
    KIWAKU_ABI friend constexpr auto operator*(ratio r, ratio<N2, D2> o) noexcept
    {
      return kwk::ratio {r.num() * o.num(), r.denom() * o.denom()};
    }

    template<typename N2, typename D2>
    KIWAKU_ABI friend constexpr auto operator/(ratio r, ratio<N2, D2> o) noexcept
    {
      return kwk::ratio {r.num() * o.denom(), r.denom() * o.num()};
    }

    template<typename N2, typename D2>
    KIWAKU_ABI friend constexpr bool operator==(ratio r, ratio<N2, D2> o) noexcept
    {
      return __::signed_product(r.num(), o.denom()) == __::signed_product(r.denom(), o.num());
    }

    template<typename N2, typename D2>
    KIWAKU_ABI friend constexpr std::strong_ordering operator<=>(ratio r, ratio<N2, D2> o) noexcept
    {
      return __::signed_order(__::signed_product(r.num(), o.denom()),
                              __::signed_product(r.denom(), o.num()),
                              __::is_negative(r.denom()) != __::is_negative(o.denom()));
    }
  };

  template<typename N, typename D, kwk::concepts::integral_arithmetic_value V>
  KIWAKU_ABI constexpr auto operator+(ratio<N, D> r, V v) noexcept
  {
    return kwk::ratio {r.num() + v * r.denom(), r.denom()};
  }

  template<typename N, typename D, kwk::concepts::integral_arithmetic_value V>
  KIWAKU_ABI constexpr auto operator+(V v, ratio<N, D> r) noexcept
  {
    return r + v;
  }

  template<typename N, typename D, kwk::concepts::integral_arithmetic_value V>
  KIWAKU_ABI constexpr auto operator-(ratio<N, D> r, V v) noexcept
  {
    return kwk::ratio {r.num() - v * r.denom(), r.denom()};
  }

  template<typename N, typename D, kwk::concepts::integral_arithmetic_value V>
  KIWAKU_ABI constexpr auto operator-(V v, ratio<N, D> r) noexcept
  {
    return kwk::ratio {v * r.denom() - r.num(), r.denom()};
  }

  template<typename N, typename D, kwk::concepts::integral_arithmetic_value V>
  KIWAKU_ABI constexpr auto operator*(ratio<N, D> r, V v) noexcept
  {
    return kwk::ratio {r.num() * v, r.denom()};
  }

  template<typename N, typename D, kwk::concepts::integral_arithmetic_value V>
  KIWAKU_ABI constexpr auto operator*(V v, ratio<N, D> r) noexcept
  {
    return r * v;
  }

  template<typename N, typename D, kwk::concepts::integral_arithmetic_value V>
  KIWAKU_ABI constexpr auto operator/(ratio<N, D> r, V v) noexcept
  {
    return kwk::ratio {r.num(), r.denom() * v};
  }

  template<typename N, typename D, kwk::concepts::integral_arithmetic_value V>
  KIWAKU_ABI constexpr std::strong_ordering operator<=>(ratio<N, D> r, V v) noexcept
  {
    return __::signed_order(__::signed_product(r.num(), 1),
                            __::signed_product(r.denom(), v),
                            __::is_negative(r.denom()));
  }

  template<typename N, typename D, kwk::concepts::integral_arithmetic_value V>
  KIWAKU_ABI constexpr std::strong_ordering operator<=>(V v, ratio<N, D> r) noexcept
  {
    auto res = r <=> v;
    if(res == std::strong_ordering::less) return std::strong_ordering::greater;
    if(res == std::strong_ordering::greater) return std::strong_ordering::less;
    return std::strong_ordering::equal;
  }

  template<typename N, typename D>
    requires(!kwk::concepts::integral_arithmetic_value<N> ||
             !kwk::concepts::integral_arithmetic_value<D>)
  struct ratio<N, D>
  {
    static_assert(kwk::concepts::integral_arithmetic_value<N>,
                  "Numerator type must be an integral type");
    static_assert(kwk::concepts::integral_arithmetic_value<D>,
                  "Denominator type must be an integral type");

    ratio(N&&, D&&) = delete;
  };

  template<class N, class D>
  ratio(N&&, D&&) -> ratio<std::unwrap_ref_decay_t<N>, std::unwrap_ref_decay_t<D>>;
}
