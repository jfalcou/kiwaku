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
#include <kiwaku/memory/utils.hpp>

namespace kwk
{
  //====================================================================================================================
  /**
    @ingroup memory
    @brief Destroy every cell of a collection.

    Destructors run in place via the position operator, skipping implicit-lifetime elements.

    ## Example:
    @include doc/memory.cpp
  **/
  //====================================================================================================================
  struct destroy_t
  {
    template<kwk::concepts::collection InOut> constexpr void operator()(InOut& io) const noexcept
    {
      using T = typename std::remove_cvref_t<InOut>::value_type;

      kwk::__::for_each(
          [ & ](auto... idxs)
          {
            if constexpr(kumi::concepts::product_type<T>)
            {
              auto refs = kwk::__::leaf_refs_of<T>(io[ idxs... ]);
              kumi::for_each(
                  [ & ](auto& r)
                  {
                    using L_t = std::remove_const_t<std::decay_t<decltype(r)>>;
                    if constexpr(!kwk::__::implicit_lifetime_type<L_t>)
                      kwk::__::destroy_at(std::addressof(r));
                  },
                  refs);
            }
            else
            {
              if constexpr(!kwk::__::implicit_lifetime_type<T>)
                kwk::__::destroy_at(std::addressof(io[ idxs... ]));
            }
          },
          io->shape());
    }
  } inline constexpr destroy {};
}
