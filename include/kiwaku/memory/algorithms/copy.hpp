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

    Iterates the source's n-dimensional shape and assigns each element across, using the position
    operator on both collections (`out[idxs...] = in[idxs...]`).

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
              // Product kind : assign leaf by leaf, so the copy never depends on a whole-record
              // `operator=` (which is not provided by every accessor). The proxies mirror the
              // kind's nesting, so each is flattened to its scalar leaf references
              // (`leaf_refs_of`) and the leaves are paired by their flat index — the same
              // flattened-leaf model the bundle addresses with. A record containing a tuple
              // flattens to its leaves (kumi's own `flatten_all` cannot: it composes record
              // names), and the const source flattens to const references, so the pairing is
              // one uniform rule for every product kind.
              auto out_p    = o[ idxs... ];
              auto in_p     = in[ idxs... ];
              auto out_refs = kwk::__::leaf_refs_of<typename Out::value_type>(out_p);
              auto in_refs  = kwk::__::leaf_refs_of<typename In::value_type>(in_p);
              [ & ]<std::size_t... L>(std::index_sequence<L...>)
              {
                ((kumi::get<L>(out_refs) = kumi::get<L>(in_refs)), ...);
              }(std::make_index_sequence<kwk::__::leaf_count_v<typename Out::value_type>> {});
            }
            else o[ idxs... ] = in[ idxs... ];
          },
          in->shape());
    }
  } inline constexpr copy {};
}
