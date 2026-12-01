//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/configuration.hpp>
#include <kiwaku/detail/detail.hpp>

namespace kwk::concepts
{
  //====================================================================================================================
  /**
    @ingroup concepts
    @brief Concept specifying a type represents an extremum.

    Has a callable returning a value convertible to `kwk::config::index_type`.

    @see @ref numeric-utility
  **/
  //====================================================================================================================
  template<typename T>
  concept extremum = requires(T x, kwk::config::index_type I) {
    { x(I) } -> std::convertible_to<kwk::config::index_type>;
  };
}
