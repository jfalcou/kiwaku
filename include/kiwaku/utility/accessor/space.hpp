//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/detail/dependencies.hpp>
#include <kiwaku/traits/stage_traits.hpp>

namespace kwk
{
  namespace __
  {
    //==================================================================================================================
    // The continuous front-gate carrier : holds a user `(pos, shape) -> pos` callable and makes it
    // the pipeline's front gate for real coordinates. The built-in quantizers (kwk::floor,
    // kwk::ceil, kwk::round, kwk::nearest) are non-templated shortcuts that claim the role
    // directly and skip this carrier — it exists so any callable (a lambda among them) can be
    // passed to the `kwk::continuous` setting. It claims the continuous role so a pipeline reports
    // real coordinates as legal, and must sit first in the chain.
    //==================================================================================================================
    template<typename Callable> struct continuous_t
    {
      using element_type = continuous_t<Callable>;

      Callable callable;

      // The stage call : forward the (pos, shape) coordinate to the carried callable verbatim.
      template<typename Position, typename Shape>
      constexpr auto operator()(Position&& p, Shape const& sh) const
      {
        return callable(KWK_FWD(p), sh);
      }
    };
  }

  // Role opt-in : the continuous carrier claims its front-gate role for any carried callable.
  template<typename Callable>
  inline constexpr bool is_continuous_v<kwk::__::continuous_t<Callable>> = true;
} // namespace kwk
