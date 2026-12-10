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
#include <kiwaku/concepts.hpp>

namespace kwk
{
  //====================================================================================================================
  /**
    @ingroup memory
    @brief Fill every cell of a collection with a value.

    Iterates the shape assigning `value` via the position operator, nested/product spaces included.

    ## Example:
    @include doc/memory.cpp
  **/
  //====================================================================================================================
  struct fill_t
  {
    template<kwk::concepts::collection InOut, typename T>
    constexpr void operator()(InOut& io, T const& value) const noexcept
    {
      kwk::__::for_each([ & ](auto... idxs) { io[ idxs... ] = value; }, io->shape());
    }
  } inline constexpr fill {};
}
