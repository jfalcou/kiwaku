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
#include <kiwaku/detail/product_type.hpp>
#include <kiwaku/concepts.hpp>

namespace kwk
{
  //====================================================================================================================
  /**
    @ingroup memory
    @brief Assigns a value to every cell of a collection.

    The cells are addressed from the base index of the collection.

    ## Example:
    @include doc/memory.cpp
  **/
  //====================================================================================================================
  struct fill_t
  {
    template<kwk::concepts::collection InOut, typename T>
    constexpr void operator()(InOut& io, T const& value) const noexcept
    {
      auto const origin = static_cast<kwk::config::position_type>(kwk::__::base_origin_of(io));
      kwk::__::for_each(
          [ & ](auto... idxs)
          { io[ origin + static_cast<kwk::config::position_type>(idxs)... ] = value; },
          io->shape());
    }
  } inline constexpr fill {};
}
