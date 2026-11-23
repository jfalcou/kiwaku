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
    // Shared recursive position traversal : map a (possibly nested) product type onto a
    // same-nesting tuple by sending every leaf coordinate through `fn`. The whole "recurse through
    // a nested index tuple, apply the leaf transform, reassemble" dance — previously hand-written
    // in every boundary and grid-selecting strategy — lives here exactly once, so a stage only
    // provides its leaf function. A scalar (non-product) position maps straight to a single `fn`
    // application.
    template<typename Pos, typename F> constexpr auto map_position(Pos&& p, F fn)
    {
      using pos_t = std::remove_cvref_t<Pos>;
      if constexpr(kumi::concepts::product_type<pos_t>)
        return kumi::map([ &fn ](auto&& e) { return map_position(KWK_FWD(e), fn); }, KWK_FWD(p));
      else return fn(KWK_FWD(p));
    }

    // Shared recursive zipped traversal : like map_position but over a `(position, shape)` leaf
    // pair, which is the recursion behind every boundary condition (clamp/wrap/mirror/extend/halo)
    // mapping each index leaf to a physical coordinate against its leaf extent. Both arguments must
    // share the same nesting so each leaf index meets its own leaf extent.
    template<typename Pos, typename Shape, typename F>
    constexpr auto map_zipped(Pos&& p, Shape&& sh, F fn)
    {
      return kumi::map(
          [ &fn ](auto&& t, auto&& s)
          {
            using t_t = std::remove_cvref_t<decltype(t)>;
            if constexpr(kumi::concepts::product_type<t_t>)
              return map_zipped(KWK_FWD(t), KWK_FWD(s), fn);
            else return fn(KWK_FWD(t), KWK_FWD(s));
          },
          KWK_FWD(p),
          KWK_FWD(sh));
    }
  }
}
