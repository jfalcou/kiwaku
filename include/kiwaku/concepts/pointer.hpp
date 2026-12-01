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

namespace kwk::concepts
{
  //====================================================================================================================
  /**
    @ingroup concepts
    @brief Concept specifying a type that behaves as an actual pointer.

    `true` when the cv/ref-stripped `T` is a C++ pointer type (`std::is_pointer`).
    Example types : `float*`, `std::byte const*`, `double* const&`.
  **/
  //====================================================================================================================
  template<typename T>
  concept pointer = std::is_pointer_v<std::remove_cvref_t<T>>;
}
