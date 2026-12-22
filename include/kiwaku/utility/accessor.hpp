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
#include <kiwaku/utility/accessor/associative.hpp>
#include <kiwaku/utility/accessor/boundaries/extensions.hpp>
#include <kiwaku/utility/accessor/boundaries/restrictions.hpp>
#include <kiwaku/utility/accessor/boundaries/window.hpp>
#include <kiwaku/utility/accessor/pipeline.hpp>
#include <kiwaku/utility/accessor/quantizers.hpp>
#include <kiwaku/utility/accessor/recursion.hpp>
#include <kiwaku/utility/accessor/space.hpp>
#include <kiwaku/utility/accessor/traversal/affine.hpp>
#include <kiwaku/utility/accessor/traversal/parametric.hpp>
#include <kiwaku/utility/modifiers/slicer.hpp>

#include <kumi/kumi.hpp>

#include <concepts>
#include <cstddef>
#include <type_traits>
#include <utility>

namespace kwk
{

  //====================================================================================================================
  /**
    @defgroup accessor Accessor
    @ingroup utility
    @brief Pipeline, stages, finder, and traits that map a position or a key to a slot

    The stages of `kwk::pipeline` are called in order, the continuous stage before the boundary
    and the sink last. The sink returns the slot. `operator|` composes stages into pipelines.

    @defgroup kiwaku_developer_accessor Accessor
    @brief Stages and finders mapping a position or a key to a slot

    The [accessor](@ref kwk_dev_accessor) of each collection is the `kwk::pipeline` (see
    @ref accessor) of stages that maps the position given to `operator[]` to the slot. The slot is
    the offset of the element in memory, counted in elements. The classes of the group are:

    - the pipeline stages.
    - the options that give boundaries or finders to collections.
    - the finder that maps keys to slots in associative collections.

    The functions build the `kwk::window` of the positions that
    boundaries accept, and apply rules to the coordinates of positions.
  **/
  //====================================================================================================================
} // namespace kwk
