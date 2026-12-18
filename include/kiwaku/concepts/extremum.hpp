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
    @brief Concept specifying a type represents an extremum.

    Has the members `offset()` and `ratio()` of an affine mapping of the extent.

    @see @ref numeric-utility
  **/
  //====================================================================================================================
  template<typename T>
  concept extremum = requires(T const& x) {
    x.offset();
    x.ratio().num();
    x.ratio().denom();
  };
}
