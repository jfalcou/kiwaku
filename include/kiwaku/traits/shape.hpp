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

namespace kwk
{
  //====================================================================================================================
  /**
    @ingroup traits
    @brief Number of leaves of a (possibly nested) product type

    `kwk::nested_size_v<T>` is the number of leaves of the product type `T` once fully flattened
  : the flat arity of `T`. A flat product has as many leaves as elements; a nested product has one
  per recursively terminal element.

    ## Example types:
    + kumi::tuple<int, int, int> (3 leaves)
    + kumi::tuple<int, kumi::tuple<int, int>> (3 leaves)

    ## Example:
    @include doc/traits.cpp
  **/
  //====================================================================================================================
  template<kumi::concepts::product_type T>
  inline constexpr std::size_t nested_size_v = kumi::size_v<kumi::result::flatten_all_t<T>>;

  //====================================================================================================================
  /**
    @ingroup traits
    @brief Whether a shape denotes a nested (inner-grouped) space

    `kwk::is_nested_shape_v<T>` is `true` when `T` is a `kwk::concepts::shape` whose innermost
  (fastest) top-level extent is itself a product — the inner group : `shape{4_c, 4_c, shape{2_c,
  2_c}}` is a 4x4 outer structure of 2x2 inner blocks. A shape with no extents, or whose innermost
  extent is a scalar (a plain multidimensional flat shape), is not nested. `void` and non-shape
  types are never nested.

    ## Example types:
    + kwk::shape{2_c, kwk::shape{3_c, 4_c}} (nested)
    + kwk::shape{2_c, 3_c} (flat)

    ## Example:
    @include doc/traits.cpp
  **/
  //====================================================================================================================
  template<typename T> inline constexpr bool is_nested_shape_v = false;

  // The constrained partial specialization keeps the trait total : a non-shape argument (`void`,
  // a scalar, a bare product) falls back to the `false` primary instead of ever instantiating the
  // storage read — the same primary + specialization pattern as `__::is_nested_extent_v`.
  template<kwk::concepts::shape Shape>
  inline constexpr bool is_nested_shape_v<Shape> = []()
  {
    using st                = typename Shape::storage_type;
    constexpr std::size_t S = kumi::size_v<st>;
    if constexpr(S == 0) return false;
    else
    {
      using innermost = kumi::element_t<S - 1, st>;
      return kumi::concepts::product_type<innermost>;
    }
  }();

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

    // Number of elements inside the inner group (the innermost axis group, at any nesting depth)
    // of a (possibly nested) shape : the product of the flat inner-axis extents, read directly
    // from the shape's last top-level group (the inner group) — no whole-shape flatten, no
    // storage-order assumption. 1 for a flat shape. SFINAE-guarded like `is_nested_shape_v` so a
    // `void` or non-shape argument never instantiates the extents read.
    template<typename Shape> consteval std::size_t inner_elems()
    {
      if constexpr(is_nested_shape_v<Shape>)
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

    // Element count of the shape's innermost axis group : the inner group's element count for a
    // statically nested shape, the last axis' extent for a flat one (when static), 0 otherwise
    // (a dynamic inner group, or no extent). This is the block length the blocked readings (the
    // field-penultimate arrangement, the tiled SoA) pace in units of — a fact of the SHAPE, read
    // here next to the traits it is built from.
    template<concepts::shape Shape> consteval std::size_t innermost_extent() noexcept
    {
      if constexpr(shape_is_static_nested_v<Shape>) return inner_elems<Shape>();
      else
      {
        using st                = typename Shape::storage_type;
        constexpr std::size_t S = kumi::size_v<st>;
        if constexpr(S == 0) return std::size_t {0};
        else
        {
          using last = kumi::element_t<S - 1, st>;
          if constexpr(requires { last::value; }) return static_cast<std::size_t>(last::value);
          else return std::size_t {0};
        }
      }
    }

    // Number of BLOCK levels a (possibly nested) shape provides : how many times the shape's last
    // extent is itself a nested group — the nesting depth of the inner group. 0 for a flat shape.
    // A multi-level (nested) interleaving paces one block level per level of the KIND's nesting,
    // innermost onto innermost, over these extents (`block_extent`).
    template<concepts::shape Shape> consteval std::size_t block_count() noexcept
    {
      if constexpr(is_nested_shape_v<Shape>)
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

    `kwk::is_static_nested_v<T>` is `true` when `T` is a nested shape (see `is_nested_shape_v`)
  whose innermost group has all-static extents — the only case in which the nested byte stepping
  (and its inner-element query) is well-defined. A nested shape whose inner group carries a dynamic
  (wildcard) extent, a flat shape, `void` and non-shape types are `false`.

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
