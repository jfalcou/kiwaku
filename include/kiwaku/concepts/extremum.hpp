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

    A type `T` models `kwk::concepts::extremum` if it has a function that can return a value
    convertible to kwk::config::index_type to be used as an index.

    ## Example types:
    + kwk::extremum

    @see @ref numeric-utility
  **/
  //====================================================================================================================
  template<typename T>
  concept extremum = requires(T x, kwk::config::index_type I) {
    { x(I) } -> std::convertible_to<kwk::config::index_type>;
  };
}
