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
    // The `kwk::continuous` carrier : wraps a user callable as the front gate for real coordinates
    // (claims the role itself).
    //==================================================================================================================
    template<typename Callable> struct continuous_t
    {
      using element_type = continuous_t<Callable>;

      Callable callable;

      // The stage call : forward the (pos, shape) coordinate to the carried callable verbatim.
      template<typename Position, typename Shape>
      constexpr auto operator()(Position&& p, Shape const& sh) const
          noexcept(noexcept(callable(KIWAKU_FWD(p), sh)))
      {
        return callable(KIWAKU_FWD(p), sh);
      }
    };
  }

  // Role opt-in : the continuous carrier claims its front-gate role for any carried callable.
  template<typename Callable>
  inline constexpr bool is_continuous_v<kwk::__::continuous_t<Callable>> = true;
} // namespace kwk
