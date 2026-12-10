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

  // Start the lifetime through a possibly-const cell reference : the two-stage const cast
  // is the same sanctioned exception as `write_through` (the blob is always writable).
  template<typename R> constexpr void start_lifetime_through_(R& r)
  {
    using T = std::remove_const_t<std::decay_t<decltype(r)>>;
    initialize_<T>(const_cast<void*>(static_cast<void const*>(std::addressof(r))));
  }

  //====================================================================================================================
  /**
    @ingroup memory
    @brief Initialize every cell of a collection.

    Implicit-lifetime elements go through `start_lifetime_as`; anything else is default-constructed.

    ## Example:
    @include doc/memory.cpp
  **/
  //====================================================================================================================
  struct initialize_t
  {
    template<kwk::concepts::collection InOut> constexpr void operator()(InOut& io) const noexcept
    {
      using T           = typename std::remove_cvref_t<InOut>::value_type;

      // The walk is the space's own domain : a based origin shifts the k-th cell to base + k of the
      // 0-based walk, so iteration never addresses below the physical origin.
      auto const origin = static_cast<kwk::config::position_type>(kwk::__::base_origin_of(io));
      kwk::__::for_each(
          [ & ](auto... idxs)
          {
            if constexpr(kumi::concepts::product_type<T>)
            {
              auto refs = kwk::__::leaf_refs_of<T>(
                  io[ origin + static_cast<kwk::config::position_type>(idxs)... ]);
              kumi::for_each([ & ](auto& r) { start_lifetime_through_(r); }, refs);
            }
            else
              start_lifetime_through_(
                  io[ origin + static_cast<kwk::config::position_type>(idxs)... ]);
          },
          io->shape());
    }
  } inline constexpr initialize {};
}
