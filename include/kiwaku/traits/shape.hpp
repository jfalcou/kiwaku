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
    // Whether `Shape` denotes a STATICALLY nested shape : a nested shape whose innermost group has
    // all-static extents — the only case in which the nested byte stepping (and its inner-element
    // query) is well-defined. A nested shape whose inner group carries a dynamic (wildcard) extent
    // is not a valid static nested reading; it addresses as a flat space, and — crucially — must
    // not instantiate the inner-element query (a hard error on a runtime extent). This is the
    // SINGLE predicate the per-leaf byte-step rule keys its nested/flat branch on, so a scalar and
    // a product share exactly one "is this a nested reading?" decision.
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

    // Whether a shape's inner group is present : whether its LAST top-level extent is itself a
    // product. The block machinery reads the inner group from the last extent (`inner_elems`,
    // `block_count`, `block_extent`), so a shape whose product extent is NOT the last — a tiled
    // shape, `shape{shape{2, 2}, 3}` — is a flat reading here, even though
    // `is_nested_product_type_v` classifies it as a nested product (any element an inner group).
    // The constrained partial specialization keeps the trait total : a non-shape argument (`void`,
    // a scalar, a bare product) falls back to the `false` primary instead of instantiating the
    // storage read.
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

    // Number of elements inside the inner group (the innermost axis group, at any nesting depth)
    // of a (possibly nested) shape : the product of the flat inner-axis extents, read directly
    // from the shape's last top-level group (the inner group) — no whole-shape flatten, no
    // storage-order assumption. 1 for a flat shape. Guarded by `has_inner_group_v` so a `void` or
    // non-shape argument never instantiates the extents read.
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

    // Extent of the last FLAT axis of a (possibly nested) shape, 0 when that extent is dynamic
    // (a wildcard) or the shape has no axis. A nested extent is descended into down to its own
    // last extent, so the answer is always a single flat axis' extent — never a group product.
    // This is the block length the blocked reading (the record axis spliced penultimate) paces in
    // units of : the axes finer than the record axis are exactly the last flat axis.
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

    // Number of BLOCK levels a (possibly nested) shape provides : how many times the shape's last
    // extent is itself a nested group — the nesting depth of the inner group. 0 for a flat shape.
    // A multi-level (nested) interleaving paces one block level per level of the KIND's nesting,
    // innermost onto innermost, over these extents (`block_extent`).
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

    // Element count (the block length) of the I-th BLOCK level (0 = innermost) of a (possibly
    // nested) shape : the extent of the I-th nested inner group, read innermost-outward. The
    // outermost level is the shape's own inner group (`inner_elems`) ; the inner levels recurse
    // into it. Precondition : I < block_count<Shape>().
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

    `kwk::is_static_nested_v<T>` is `true` when `T` is a nested shape (see
  `is_nested_product_type_v`) whose innermost group has all-static extents — the only case in
  which the nested byte stepping (and its inner-element query) is well-defined. A nested shape
  whose inner group carries a dynamic (wildcard) extent, a flat shape, `void` and non-shape types
  are `false`.

    ## Example types:
    + kwk::shape{2_c, kwk::shape{3_c, 4_c}} (static nested)
    + kwk::shape{2_c, kwk::shape{3_c, kwk::_}} (nested, dynamic inner group)

    ## Example:
    @include doc/traits.cpp
  **/
  //====================================================================================================================
  template<typename T> inline constexpr bool is_static_nested_v = false;

  template<kwk::concepts::shape Shape>
  inline constexpr bool is_static_nested_v<Shape> = kwk::__::shape_is_static_nested_v<Shape>;
}
