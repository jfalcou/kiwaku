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

#include <type_traits>
#include <utility>

namespace kwk
{
  namespace __
  {
    template<std::size_t> using walk_index_t = kwk::config::index_type;

    template<typename Func, typename Dimensions>
    inline constexpr bool nothrow_walk_v = []<std::size_t... I>(std::index_sequence<I...>)
    { return std::is_nothrow_invocable_v<Func&, walk_index_t<I>...>; }(
        std::make_index_sequence<
            kumi::size_v<decltype(kumi::flatten_all(std::declval<Dimensions>()))>> {});

    template<std::size_t I, typename Func, typename Extents, typename... Is>
    constexpr void walk(Func& f, Extents const& extents, Is... is)
    {
      if constexpr(I == kumi::size_v<Extents>) f(is...);
      else
        for(kwk::config::index_type i = 0; i < kumi::get<I>(extents); ++i)
          __::walk<I + 1>(f, extents, is..., i);
    }

    //==================================================================================================================
    /**
      @var for_each
      @ingroup kiwaku_developer_builder
      @brief Calls a function with the coordinates of each element of a shape

      The call `for_each(f, d)` invokes `f(i...)` once per element of the shape `d`, with a
      coordinate per flattened extent. The coordinates start at 0 and are of the type
      `kwk::config::index_type`. The first axis is the outermost loop, and a shape with no extents
      gives a single call with no arguments.

      The algorithms `kwk::copy` and `kwk::fill` and the function `for_each_cell` walk the shape of
      a collection with it. The builder walks the positions of a shape with it to find two
      positions that a stride maps to the same slot.

      ## Example:
      @snippet{trimleft} doc/developer/options_internals.cpp for_each
    **/
    //==================================================================================================================
    struct for_each_t
    {
      template<typename Func, typename Dimensions>
      constexpr void operator()(Func f, Dimensions&& d) const
          noexcept(nothrow_walk_v<Func, Dimensions>)
      {
        // Flat leaf extents, row-major : one coordinate per flat dimension (matching `c[idxs...]`).
        auto const extents = kumi::apply([](auto... e) { return kumi::tuple {e...}; },
                                         kumi::flatten_all(KIWAKU_FWD(d)));
        __::walk<0>(f, extents);
      }
    } inline constexpr for_each;
  }
}
