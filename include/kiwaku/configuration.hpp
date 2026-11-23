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
// Check if the user has provided a custom configuration file in their include path
//======================================================================================================================
#if __has_include(<kwk_config.hpp>)
#include <kwk_config.hpp>
#else
//======================================================================================================================
/**
  @namespace kwk::config
  @brief Library configuration knobs

  Type-level defaults the rest of the library derives from. The three knobs below describe the
  three numeric domains of the library :

    - `size_type`     : the extent of one axis, and its stride — signed, so reversed (negative)
                        strides stay representable;
    - `index_type`    : one coordinate along an axis, the domain `indexes()` and every slicer
                        iterate over — signed, so it composes with the (signed) `kwk::extremum`
                        offsets without sign-compare friction;
    - `position_type` : a flat element offset in the storage domain, the operand of the byte
                        step (`index * byte_stride`) — wide (64-bit), because it spans the whole
                        (possibly multi-dimensional) space.
**/
//======================================================================================================================
namespace kwk::config
{
  //====================================================================================================================
  /**
    @ingroup configuration
    @brief The size type used for KIWAKU's runtime extents and stride values

    The width of every dynamic extent and stride, and the type `size()`/`cosize()` are reported
    in. Defaults to `int`; override it from a user `kwk_config.hpp` to change the address space
    the library operates over.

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

    The number of elements from the storage origin to a given element (or to the start of a
    sub-view), the operand of the byte step `index * byte_stride` of a read. It spans the whole
    -- possibly multi-dimensional -- space, so it stays wide. Defaults to `std::size_t`.
  **/
  //====================================================================================================================
  using position_type = std::size_t;
}
#endif
