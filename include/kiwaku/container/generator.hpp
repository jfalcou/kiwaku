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
    @brief Function object that builds a generator, a collection whose elements a callable
           computes

    The call passes the option `kwk::callable = f` to the builder, followed by the call's options.
    A generator has no storage. Reading an element calls `f` with the slot of the element and
    never with its position: over the shape `{3_c, 4_c}`, the element at the position
    \f$(2, 3)\f$ is `f(11)`. `f` is invocable with a `kwk::config::position_type`.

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
    @brief The type that `kwk::generator` returns for a callable of type `F` and options of types
           `Opts`

    @tparam F the callable's type.
    @tparam Opts the option types.
  **/
  //====================================================================================================================
  template<typename F, kumi::concepts::field... Opts>
  using generator_t = decltype(generator(std::declval<F>(), std::declval<Opts>()...));
}
