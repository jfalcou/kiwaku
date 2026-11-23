//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/configuration.hpp>
#include <kiwaku/container/builder.hpp>

#include <type_traits>

namespace kwk
{
  //====================================================================================================================
  /**
    @ingroup container
    @brief Generator factory : builds a function-backed (no-allocation) collection.

    The three space factories differ only in the value backend of the collection they build:
    - `kwk::table` — owns the memory it stores into (allocation).
    - `kwk::view` — borrows an existing region (non-owning, zero-copy).
    - `kwk::generator` — computes every value from a callable (function-backed, no storage at
      all).

    The callable `f` maps a flat index to a value : the resulting collection never allocates
    memory and evaluates every read on the fly. It is the natural backend for functionally-defined
    spaces (ramps, constants, procedural data). The callable rides the bag as the `kwk::callable`
    option and is packed into the collection itself as its value-sink terminal.

    ## Example:
    @include doc/generator.cpp
  **/
  //====================================================================================================================
  struct generator_type
  {
    template<typename F, kumi::concepts::field... Options>
      requires std::invocable<F, kwk::config::position_type>
    KWK_ABI constexpr auto operator()(F f, Options&&... opts) const
    {
      return builder(kwk::options {kwk::callable = f, KWK_FWD(opts)...});
    }
  } inline constexpr generator;

  //====================================================================================================================
  /**
    @ingroup container
    @brief Computes the concrete type of a `kwk::generator` built with the callable `F` and the
           given `Opts`.

    @tparam F the callable type mapping a flat index to a value.
    @tparam Opts the setting field types passed to `kwk::generator`.
  **/
  //====================================================================================================================
  template<typename F, kumi::concepts::field... Opts>
  using generator_t = decltype(generator(std::declval<F>(), std::declval<Opts>()...));
}
