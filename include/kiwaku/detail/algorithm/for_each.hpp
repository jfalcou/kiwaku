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

namespace kwk
{
  namespace __
  {
    struct iterator
    {
      template<typename Dimension, typename Func, typename... Is>
      constexpr auto operator()(Func f, Dimension d, Is... is) const noexcept
      {
        for(kwk::config::index_type i = 0; i < d; ++i) f(is..., i);
      }
    } inline constexpr iteration;

    struct for_each_t
    {
      template<typename Func, typename Dimensions>
      constexpr auto operator()(Func f, Dimensions&& d) const noexcept
      {
        // Flat leaf extents, row-major : one coordinate per flat dimension (matching `c[idxs...]`).
        auto leaf_extents = kumi::flatten_all(KIWAKU_FWD(d));
        return kumi::fold_right([](auto m, auto acc)
                                { return kumi::bind_front(iteration, acc, m); },
                                leaf_extents,
                                KIWAKU_FWD(f))();
      }
    } inline constexpr for_each;
  }
}
