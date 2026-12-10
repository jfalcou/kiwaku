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

    The callable `f` maps a flat index to a value; reads evaluate on the fly, no allocation.

    ## Example:
    @include doc/generator.cpp
  **/
  //====================================================================================================================
  struct generator_type
  {
    template<typename F, kumi::concepts::field... Options>
      requires std::invocable<F, kwk::config::position_type>
    KIWAKU_ABI constexpr auto operator()(F f, Options&&... opts) const
    {
      return builder(kwk::options {kwk::callable = f, KIWAKU_FWD(opts)...});
    }
  } inline constexpr generator;

  //====================================================================================================================
  /**
    @ingroup container
    @brief Concrete type of a `kwk::generator` built with callable `F` and `Opts`.

    @tparam F the callable type mapping a flat index to a value.
    @tparam Opts the setting field types passed to `kwk::generator`.
  **/
  //====================================================================================================================
  template<typename F, kumi::concepts::field... Opts>
  using generator_t = decltype(generator(std::declval<F>(), std::declval<Opts>()...));
}
