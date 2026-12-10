//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/detail/detail.hpp>

namespace kwk
{
  //====================================================================================================================
  /**
    @ingroup traits
    @brief Checks if a type is the wildcard extent

    True when the cv/ref-stripped `T` is `kwk::wildcard_t` — the `kwk::_` fully-dynamic marker.

    ## Example:
    @include doc/traits.cpp
  **/
  //====================================================================================================================
  template<typename T>
  inline constexpr bool is_wildcard_v = std::same_as<std::remove_cvref_t<T>, kwk::wildcard_t>;
}
