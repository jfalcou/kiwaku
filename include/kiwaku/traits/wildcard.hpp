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

    A type `T` models `kwk::is_wildcard_v` if, once `cv`-qualifiers and references are stripped, it
    is `kwk::wildcard_t` — the `kwk::_` placeholder marking a fully dynamic extent.

    ## Example types:
    + kwk::wildcard_t
    + int (not a wildcard)

    ## Example:
    @include doc/traits.cpp
  **/
  //====================================================================================================================
  template<typename T>
  inline constexpr bool is_wildcard_v = std::same_as<std::remove_cvref_t<T>, kwk::wildcard_t>;
}
