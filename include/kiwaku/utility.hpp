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
    @defgroup utility Miscellaneous Helpers
    @brief    Quality of Life helpers

    @{
      @defgroup meta-utility Meta-programming Utilities
      @brief    Meta-programming utilities
    @}

    @defgroup kiwaku_developer_slicing Slicing
    @brief Types and functions resolving a slicer against an extent

    A slicer selects indices along an axis by a start, a stop, and a step. Given the axis extent,
    the functions resolve a slicer to the run of indices that the slicer selects. A run has a
    first index, a count, and a step. The subscript of a [layout](@ref kwk_dev_layout) calls the
    functions to compute the shape, the stride, and the first position of a slice.
  **/
  //====================================================================================================================
}

#include <kiwaku/detail/detail.hpp>
#include <kiwaku/utility/numeric.hpp>
#include <kiwaku/utility/modifiers.hpp>
#include <kiwaku/utility/range.hpp>
#include <kiwaku/utility/layout.hpp>
#include <kiwaku/utility/accessor.hpp>
#include <kiwaku/utility/topology.hpp>
