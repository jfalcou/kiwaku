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
#include <kiwaku/memory/utils.hpp>

namespace kwk
{
  //====================================================================================================================
  /**
    @ingroup memory
    @brief Assigns a value to every cell of a collection.

    The function writes each element through `operator[]` and never reads `data()`, so it accepts
    any stride and any storage order. The cells are addressed from the base index of the
    collection. A call on read-only cells does not compile: a view over const data, or a table of
    a const kind.

    The call is `noexcept` when neither the access to a cell nor the assignment of `value` to it
    can throw.

    ## Example:
    @include doc/memory.cpp
  **/
  //====================================================================================================================
  struct fill_t
  {
    template<kwk::concepts::collection InOut, typename T>
      requires(kwk::__::writable_cells<InOut>)
    constexpr void operator()(InOut& io, T const& value) const
        noexcept(kwk::__::nothrow_cell_write_v<InOut, T>)
    {
      auto const origin = static_cast<kwk::config::position_type>(kwk::__::base_origin_of(io));
      kwk::__::for_each(
          [ & ](auto... idxs)
          { io[ origin + static_cast<kwk::config::position_type>(idxs)... ] = value; },
          io->shape());
    }
  } inline constexpr fill {};
}
