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
    @brief Copy every cell of `in` into the corresponding cell of `out`.

    Iterates the source's shape, assigning `out[idxs...] = in[idxs...]` via the position operator.

    ## Example:
    @include doc/memory.cpp
  **/
  //====================================================================================================================
  struct copy_t
  {
    template<kwk::concepts::collection Out, kwk::concepts::collection In>
    constexpr void operator()(Out& o, In const& in) const noexcept
    {
      kwk::__::for_each(
          [ & ](auto... idxs)
          {
            if constexpr(kumi::concepts::product_type<typename Out::value_type>)
            {
              // Product kind : assign leaf by leaf — not every accessor provides a whole-record
              // `operator=`.
              auto out_p    = o[ idxs... ];
              auto in_p     = in[ idxs... ];
              auto out_refs = kwk::__::leaf_refs_of<typename Out::value_type>(out_p);
              auto in_refs  = kwk::__::leaf_refs_of<typename In::value_type>(in_p);
              kumi::for_each(
                  [](auto& o_ref, auto const& i_ref) { o_ref = i_ref; }, out_refs, in_refs);
            }
            else o[ idxs... ] = in[ idxs... ];
          },
          in->shape());
    }
  } inline constexpr copy {};
}
