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
    @defgroup concepts Concepts
    @brief    Concepts used throughout KIWAKU

    Constraints on template parameters : value, extent, extremum, slicer, layout, fully,
    allocator, pointer, range, collection.
  **/
  //====================================================================================================================
}

#include <kiwaku/detail/detail.hpp>
#include <kiwaku/concepts/value.hpp>
#include <kiwaku/concepts/extent.hpp>
#include <kiwaku/concepts/extremum.hpp>
#include <kiwaku/concepts/slicer.hpp>
#include <kiwaku/concepts/layout.hpp>
#include <kiwaku/concepts/fully.hpp>
#include <kiwaku/concepts/allocator.hpp>
#include <kiwaku/concepts/pointer.hpp>
#include <kiwaku/concepts/range.hpp>
#include <kiwaku/concepts/collection.hpp>
#include <kiwaku/traits/wildcard.hpp>
#include <kiwaku/traits/traits.hpp>
