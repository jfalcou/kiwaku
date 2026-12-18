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
    /**
      @ingroup kiwaku_developer_accessor
      @brief The continuous stage that wraps a callable given to `kwk::continuous`

      The stage calls the callable with the position and the shape, and returns its result. The
      callable returns a position with integral coordinates. `kwk::is_continuous_v` is true for
      the class, which makes the pipeline callable with floating coordinates.

      @tparam Callable the type of the callable, called as `callable(position, shape)`.
    **/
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
