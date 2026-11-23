//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

namespace kwk
{
  //====================================================================================================================
  /**
    @class wildcard_t
    @ingroup numeric-utility
    @brief The wildcard type : an unknown (dynamic) extent.

    The type behind `kwk::_`. It marks a dimension whose extent is not known at compile time : a
    shape/stride dimension written as `kwk::_` is a dynamic one. It compares unequal to any
    concrete value and propagates through multiplication (`kwk::_ * anything` is still
    `kwk::_`), so a product containing a wildcard stays dynamic.

    ## Example:
    @include doc/numeric.cpp
  **/
  //====================================================================================================================
  struct wildcard_t
  {
    using value_type                          = std::size_t;
    static constexpr value_type         value = 0;

    consteval                           operator value_type() const noexcept { return value; }

    KWK_ABI friend constexpr bool       operator==(wildcard_t, wildcard_t) { return true; }

    KWK_ABI friend constexpr bool       operator==(wildcard_t, auto) { return false; }

    KWK_ABI friend constexpr bool       operator==(auto, wildcard_t) { return false; }

    KWK_ABI friend constexpr wildcard_t operator*(wildcard_t, wildcard_t) noexcept { return {}; }

    KWK_ABI friend constexpr wildcard_t operator*(wildcard_t, auto) noexcept { return {}; }

    KWK_ABI friend constexpr wildcard_t operator*(auto, wildcard_t) noexcept { return {}; }

    template<typename CharT, typename Traits>
    friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                         wildcard_t) noexcept
    {
      return os << "_";
    }
  };

  //====================================================================================================================
  /**
    @ingroup numeric-utility
    @brief The global wildcard instance : the dynamic-extent marker used in shapes, strides and
           slicers.
  **/
  //====================================================================================================================
  inline constexpr wildcard_t _ {};
}
