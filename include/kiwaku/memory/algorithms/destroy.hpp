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
#include <kiwaku/memory/algorithms/initialize.hpp>

namespace kwk
{
  //====================================================================================================================
  /**
    @ingroup memory
    @brief Destroy every cell of a collection.

    Calls each element's destructor in place through the collection's position operator.
    Implicit-lifetime elements (scalars, aggregates, trivial types) need no destructor and are
    left alone; a product kind destroys every non-implicit leaf of the cell.

    ## Example:
    @include doc/memory.cpp
  **/
  //====================================================================================================================
  struct destroy_t
  {
    template<kwk::concepts::collection InOut> constexpr void operator()(InOut& io) const noexcept
    {
      using T = typename std::remove_cvref_t<InOut>::value_type;

      // Product kind : destroy every flattened leaf of the cell, one leaf at a time (implicit-
      // lifetime leaves need no destructor), so the rule is the same for scalar and product
      // elements.
      kwk::__::for_each(
          [ & ](auto... idxs)
          {
            if constexpr(kumi::concepts::product_type<T>)
            {
              auto refs = kwk::__::leaf_refs_of<T>(io[ idxs... ]);
              [ & ]<std::size_t... L>(std::index_sequence<L...>)
              {
                ((
                     [ & ]
                     {
                       using L_t = std::remove_const_t<std::decay_t<decltype(kumi::get<L>(refs))>>;
                       if constexpr(!kwk::__::implicit_lifetime_type<L_t>)
                         kwk::__::destroy_at(std::addressof(kumi::get<L>(refs)));
                     }()),
                 ...);
              }(std::make_index_sequence<kwk::__::leaf_count_v<T>> {});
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
