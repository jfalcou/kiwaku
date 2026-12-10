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
  **/
  //====================================================================================================================
} // namespace kwk
