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

namespace kwk
{
  namespace __
  {
    // Map a (possibly nested) position through `fn` leaf-wise, into tuples of the same nesting : a
    // scalar maps to one application.
    template<typename Pos, typename F> constexpr auto map_position(Pos&& p, F fn)
    {
      using pos_t = std::remove_cvref_t<Pos>;
      if constexpr(kumi::concepts::product_type<pos_t>)
        return kumi::apply([ &fn ](auto&&... e)
                           { return kumi::make_tuple(map_position(KIWAKU_FWD(e), fn)...); },
                           KIWAKU_FWD(p));
      else return fn(KIWAKU_FWD(p));
    }

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_accessor
      @brief Applies a function to each coordinate of a position and to the extent of its axis

      @param p the position.
      @param sh the shape, nested as the position.
      @param fn the function, called as `fn(t, n)` with a coordinate and an extent.
      @return a tuple of the results, nested as the position.
    **/
    //==================================================================================================================
    template<typename Pos, typename Shape, typename F>
    constexpr auto map_zipped(Pos&& p, Shape&& sh, F fn)
    {
      return kumi::map(
          [ &fn ](auto&& t, auto&& s)
          {
            using t_t = std::remove_cvref_t<decltype(t)>;
            if constexpr(kumi::concepts::product_type<t_t>)
              return map_zipped(KIWAKU_FWD(t), KIWAKU_FWD(s), fn);
            else return fn(KIWAKU_FWD(t), KIWAKU_FWD(s));
          },
          KIWAKU_FWD(p),
          KIWAKU_FWD(sh));
    }
  }
}
