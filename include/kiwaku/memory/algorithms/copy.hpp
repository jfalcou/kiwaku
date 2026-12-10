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

    Each space is addressed at its own domain : a based origin shifts the walk by its base origin.

    ## Example:
    @include doc/memory.cpp
  **/
  //====================================================================================================================
  struct copy_t
  {
    template<kwk::concepts::collection Out, kwk::concepts::collection In>
    constexpr void operator()(Out& o, In const& in) const noexcept
    {
      // Each side walks its own domain : a based origin shifts the k-th cell to base + k of the
      // 0-based walk, never addressing below the physical origin.
      auto const d0 = static_cast<kwk::config::position_type>(kwk::__::base_origin_of(o));
      auto const s0 = static_cast<kwk::config::position_type>(kwk::__::base_origin_of(in));
      kwk::__::for_each(
          [ & ](auto... idxs)
          {
            if constexpr(kumi::concepts::product_type<typename Out::value_type>)
            {
              // Leaf-by-leaf assignment : no whole-record `operator=` (not provided by every
              // accessor); `flatten_all` can't pair record tuples, so leaves pair by flat index.
              auto out_p    = o[ d0 + static_cast<kwk::config::position_type>(idxs)... ];
              auto in_p     = in[ s0 + static_cast<kwk::config::position_type>(idxs)... ];
              auto out_refs = kwk::__::leaf_refs_of<typename Out::value_type>(out_p);
              auto in_refs  = kwk::__::leaf_refs_of<typename In::value_type>(in_p);
              kumi::for_each([](auto& o_ref, auto const& i_ref)
                             { __::write_through(o_ref, i_ref); },
                             out_refs,
                             in_refs);
            }
            else
            {
              // A const kind's constness lands in the fiber (the position operator yields a const
              // reference) : the write goes through `write_through`, the blob is always writable.
              auto& d = o[ d0 + static_cast<kwk::config::position_type>(idxs)... ];
              __::write_through(d, in[ s0 + static_cast<kwk::config::position_type>(idxs)... ]);
            }
          },
          in->shape());
    }
  } inline constexpr copy {};
}
