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
    @defgroup numeric-utility Numeric Utilities
    @ingroup utility
    @brief    Arithmetic Operation utilities

    This module defines various functions, types and variables to handle arithmetic in a flexible
    way : compile-time `constant`/`fixed<Value>`, the rational `ratio`, and the affine `extremum`
    (the `begin`/`end` descriptors).

    ## Example:
    @include doc/numeric.cpp
  **/
  //====================================================================================================================
}

#include <kiwaku/utility/numeric/fixed.hpp>
#include <kiwaku/utility/numeric/ratio.hpp>
#include <kiwaku/utility/numeric/wildcard.hpp>
#include <kiwaku/utility/numeric/extremum.hpp>
