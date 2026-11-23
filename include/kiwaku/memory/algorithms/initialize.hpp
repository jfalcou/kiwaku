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
  template<typename T> constexpr void initialize_(void* p)
  {
    if constexpr(kwk::__::implicit_lifetime_type<T>) kwk::__::start_lifetime_as<T>(p);
    else ::new(p) T;
  }

  //====================================================================================================================
  /**
    @ingroup memory
    @brief Initialize every cell of a collection.

    Constructs each element in place through the collection's position operator : implicit-
    lifetime elements (scalars, aggregates, trivial types) go through `start_lifetime_as`,
    anything else is default-constructed. A product kind initializes every flattened leaf of the
    cell.

    ## Example:
    @include doc/memory.cpp
  **/
  //====================================================================================================================
  struct initialize_t
  {
    template<kwk::concepts::collection InOut> constexpr void operator()(InOut& io) const noexcept
    {
      using T = typename std::remove_cvref_t<InOut>::value_type;

      // Product kind : start the lifetime of every flattened leaf of the cell, one leaf at a time,
      // so the rule is the same for scalar and product elements.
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
                       initialize_<L_t>(const_cast<void*>(
                           static_cast<void const*>(std::addressof(kumi::get<L>(refs)))));
                     }()),
                 ...);
              }(std::make_index_sequence<kwk::__::leaf_count_v<T>> {});
            }
            else
              initialize_<std::remove_const_t<T>>(
                  const_cast<void*>(static_cast<void const*>(&io[ idxs... ])));
          },
          io->shape());
    }
  } inline constexpr initialize {};
}
