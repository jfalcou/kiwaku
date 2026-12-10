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

    The type behind `kwk::_` : unequal to any concrete value, propagates through multiplication.

    ## Example:
    @include doc/numeric.cpp
  **/
  //====================================================================================================================
  struct wildcard_t
  {
    using value_type                             = std::size_t;
    static constexpr value_type            value = 0;

    consteval                              operator value_type() const noexcept { return value; }

    KIWAKU_ABI friend constexpr bool       operator==(wildcard_t, wildcard_t) { return true; }

    KIWAKU_ABI friend constexpr bool       operator==(wildcard_t, auto) { return false; }

    KIWAKU_ABI friend constexpr bool       operator==(auto, wildcard_t) { return false; }

    KIWAKU_ABI friend constexpr wildcard_t operator*(wildcard_t, wildcard_t) noexcept { return {}; }

    KIWAKU_ABI friend constexpr wildcard_t operator*(wildcard_t, auto) noexcept { return {}; }

    KIWAKU_ABI friend constexpr wildcard_t operator*(auto, wildcard_t) noexcept { return {}; }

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
