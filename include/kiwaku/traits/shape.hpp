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
#include <kiwaku/concepts/layout.hpp>
#include <kiwaku/concepts/fully.hpp>
#include <kiwaku/traits/product_type.hpp>

namespace kwk
{
  namespace __
  {
    // Static nested shape : innermost group fully static — the only valid nested byte-step (inner
    // query hard-errors on a runtime extent).
    template<kwk::concepts::shape Shape>
    inline constexpr bool shape_is_static_nested_v = []()
    {
      using st                = typename Shape::storage_type;
      constexpr std::size_t S = kumi::size_v<st>;
      if constexpr(S == 0) return false;
      else
      {
        using last = kumi::element_t<S - 1, st>;
        if constexpr(kumi::concepts::product_type<last>) return kwk::concepts::fully_static<last>;
        else return false;
      }
    }();

    // True when the last top-level extent is a product : the block machinery reads the inner group
    // from it.
    template<typename Shape> inline constexpr bool has_inner_group_v = false;

    template<kwk::concepts::shape Shape>
    inline constexpr bool has_inner_group_v<Shape> = []()
    {
      using st                = typename Shape::storage_type;
      constexpr std::size_t S = kumi::size_v<st>;
      if constexpr(S == 0) return false;
      else
      {
        using last = kumi::element_t<S - 1, st>;
        return kumi::concepts::product_type<last>;
      }
    }();

    // Product of the inner group's flat axis extents (1 for a flat shape), read from the last
    // top-level group.
    template<typename Shape> consteval std::size_t inner_elems()
    {
      if constexpr(has_inner_group_v<Shape>)
      {
        constexpr std::size_t S = kumi::size_v<Shape>;
        using inner             = kumi::element_t<S - 1, Shape>;
        return kumi::map_reduce([](auto e) { return static_cast<std::size_t>(e); },
                                kumi::function::multiplies,
                                kumi::flatten_all(inner {}),
                                std::size_t {1});
      }
      else return std::size_t {1};
    }

    // Extent of the last flat axis, descended into nested groups (0 for a dynamic extent or no
    // axis).
    template<typename Ext> consteval std::size_t last_extent_of() noexcept
    {
      if constexpr(kumi::concepts::product_type<Ext>)
      {
        constexpr std::size_t N = kumi::size_v<Ext>;
        if constexpr(N == 0) return std::size_t {0};
        else return last_extent_of<kumi::element_t<N - 1, Ext>>();
      }
      else if constexpr(requires { Ext::value; }) return static_cast<std::size_t>(Ext::value);
      else return std::size_t {0}; // a dynamic (wildcard) extent
    }

    template<concepts::shape Shape> consteval std::size_t last_extent() noexcept
    {
      using st                = typename Shape::storage_type;
      constexpr std::size_t S = kumi::size_v<st>;
      if constexpr(S == 0) return std::size_t {0};
      else return last_extent_of<kumi::element_t<S - 1, st>>();
    }

    // Nesting depth of the inner group : how many block levels (0 for a flat shape).
    template<concepts::shape Shape> consteval std::size_t block_count() noexcept
    {
      if constexpr(has_inner_group_v<Shape>)
      {
        constexpr std::size_t S = kumi::size_v<Shape>;
        using Inner             = kumi::element_t<S - 1, Shape>;
        return std::size_t {1} + block_count<Inner>();
      }
      else return std::size_t {0};
    }

    // Extent (block length) of the I-th block level, innermost-outward ; precondition : I <
    // block_count<Shape>().
    template<std::size_t I, concepts::shape Shape> consteval std::size_t block_extent() noexcept
    {
      static_assert(I < block_count<Shape>(), "block_extent: level out of range");
      if constexpr(I + 1 == block_count<Shape>()) return inner_elems<Shape>();
      else
      {
        constexpr std::size_t S = kumi::size_v<Shape>;
        using Inner             = kumi::element_t<S - 1, Shape>;
        return block_extent<I, Inner>();
      }
    }
  }

  //====================================================================================================================
  /**
    @ingroup traits
    @brief Whether a shape is a valid (static) nested reading

    `true` when the innermost group has all-static extents; nested byte stepping is well-defined.

    ## Example:
    @include doc/traits.cpp
  **/
  //====================================================================================================================
  template<typename T> inline constexpr bool is_static_nested_v = false;

  template<kwk::concepts::shape Shape>
  inline constexpr bool is_static_nested_v<Shape> = kwk::__::shape_is_static_nested_v<Shape>;
}
