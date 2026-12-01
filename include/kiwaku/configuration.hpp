//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <cstddef>

//======================================================================================================================
#if __has_include(<kwk_config.hpp>)
#include <kwk_config.hpp>
#else
//======================================================================================================================
/**
  @namespace kwk::config
  @brief Library configuration knobs

  Type-level defaults the rest of the library derives from : `size_type`, `index_type` and
  `position_type`, one per numeric domain of the library.
**/
//======================================================================================================================
namespace kwk::config
{
  //====================================================================================================================
  /**
    @ingroup configuration
    @brief The size type used for KIWAKU's runtime extents and stride values

    The width of every dynamic extent and stride; `size()`/`cosize()` report it. Defaults to `int`.

    ## Example:
    @include doc/configuration.cpp
  **/
  //====================================================================================================================
  using size_type     = int;

  //====================================================================================================================
  /**
    @ingroup configuration
    @brief The index type : one coordinate along an axis of a shape

    The domain `indexes(dim)` enumerates and every `kwk::slicer` iterates over, signed so it
    composes directly with the (signed) offsets of `kwk::extremum` descriptors. Defaults to `int`.
  **/
  //====================================================================================================================
  using index_type    = int;

  //====================================================================================================================
  /**
    @ingroup configuration
    @brief The position type : a flat element offset in the storage domain

    The number of elements from the storage origin, the operand of the byte step `index *
  byte_stride` of a read ; it spans the whole space so it stays wide. Defaults to `std::size_t`.
  **/
  //====================================================================================================================
  using position_type = std::size_t;
}
#endif
