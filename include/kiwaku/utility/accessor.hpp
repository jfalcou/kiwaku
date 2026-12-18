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
#include <kiwaku/utility/accessor/pipeline.hpp>
#include <kiwaku/utility/accessor/quantizers.hpp>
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
    @brief The address pipeline : a coordinate flows through composable stages into one sink.

    `coord -> [continuous?] -> [adapters...] -> [restriction?] -> sink` ; `?` stages are
    optional, chains compose with `operator|`, and the sink is mandatory, last, unique.

    @defgroup kiwaku_developer_accessor Accessor
    @brief Stages and finders mapping a position or a key to a slot

    An [accessor](@ref kwk_dev_accessor) is a pipeline of stages that maps the position given to
    `operator[]` to a slot, the rank of an element in memory. The classes are the stages of a
    pipeline, the options that give a boundary or a finder to a collection, and the finder that
    maps a key to a slot in an associative collection. The functions build the window of the
    positions that a boundary accepts, and apply a rule to each coordinate of a position.
  **/
  //====================================================================================================================
} // namespace kwk
