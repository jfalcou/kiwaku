//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/traits/dimension.hpp>
#include <kiwaku/traits/product_type.hpp>
#include <kiwaku/traits/shape.hpp>
#include <kiwaku/utility/layout/axes.hpp>
#include <kiwaku/utility/layout/storage_order.hpp>
#include <kiwaku/utility/layout/shape.hpp>
#include <kiwaku/utility/layout/stride.hpp>

namespace kwk
{
  //====================================================================================================================
  /**
    @defgroup layout-utility Layout Utilities
    @ingroup utility
    @brief    Layout Management utilities

    This module defines various functions, types and variables to handle container layout in a
    flexible way. There is no need to store a storage order at this level, the storage order
    simply being a compile time permutation it can always be retrieved from the higher level to
    recompute a new layout.

    ## Example:
    @include doc/layout.cpp
  **/
  //====================================================================================================================

  namespace __
  {
    struct layout_id;

    /*
      leaf / drop-leaf helpers (layout-driven access)

      A nested space is a product in which a "leaf" is a plain (non-product) extent. Partially
      indexing the space consumes `K` leaves from the front of the structure; the remainder must
      be re-expressible as a clean shape/stride with the PARENT's inner-group boundary, which
      `subview_renest` guarantees.
    */
    // Drop K leaves from the front of a nested tuple, preserving the nested structure of the
    // remainder (the inner group's nesting survives when outer extents remain).
    template<std::size_t K, kumi::concepts::product_type T>
    constexpr auto drop_leaves(T const& t, kumi::index_t<K>)
    {
      if constexpr(K == 0 || kumi::size_v<T> == 0) return t;
      else
      {
        using elem0 = std::remove_cvref_t<kumi::element_t<0, T>>;
        if constexpr(kumi::concepts::product_type<elem0>)
        {
          constexpr std::size_t F0 = nested_size_v<elem0>;
          if constexpr(F0 >= K)
            return kumi::cat(drop_leaves(get<0>(t), kumi::index_t<K> {}), kumi::pop_front(t));
          else return drop_leaves(kumi::pop_front(t), kumi::index_t<K - F0> {});
        }
        else return drop_leaves(kumi::pop_front(t), kumi::index_t<K - 1> {});
      }
    }

    // The flat-axis count of `T`'s last top-level product group (the inner group) : 0 when `T`
    // is flat or its last top-level extent is a scalar (which cannot act as an inner group).
    // Everything before it is the outer structure of inner blocks.
    template<kumi::concepts::product_type T>
    inline constexpr std::size_t inner_group_ndim = []()
    {
      constexpr auto S = kumi::size_v<T>;
      if constexpr(S == 0) return std::size_t {0};
      else
      {
        using last = kumi::element_t<S - 1, T>;
        if constexpr(kumi::concepts::product_type<last>) return nested_size_v<last>;
        else return std::size_t {0};
      }
    }();

    // True when consuming K flat leaves lands exactly on the inner-group boundary : the remainder
    // is the inner group itself, which `subview_renest` re-expresses as a sole top-level extent
    // of the target kind (its block level must be kept, not flattened by `as_shape` / `as_stride`).
    template<std::size_t K, kumi::concepts::product_type T>
    inline constexpr bool is_group_remainder =
        (inner_group_ndim<T> > 0) &&
        (K == kumi::size_v<kumi::result::flatten_all_t<T>> - inner_group_ndim<T>);

    // The sub-view structure after consuming K flat leaves from the front, re-nested so its
    // inner-group boundary is the PARENT's : when outer extents remain (K < G), the inner group
    // is kept intact (its nesting preserved); when the cut lands exactly on the inner-group
    // boundary (`is_group_remainder`), the remainder IS the inner group — it is re-expressed as a
    // sole top-level extent of the target kind (shape_t / stride_t), because flattening it would
    // drop its block level and the flat walk would mis-pace the records over it; when the cut is
    // inside the inner group (K > G), the remainder lies within a single parent inner block and
    // is flat — re-nesting it would expose an inner group as a spurious new inner group.
    template<std::size_t K, template<auto...> class Target, kumi::concepts::product_type T>
    constexpr auto subview_renest(T const& t)
    {
      using flat_t                = kumi::result::flatten_all_t<T>;
      constexpr std::size_t total = kumi::size_v<flat_t>;
      constexpr std::size_t G     = total - inner_group_ndim<T>;
      if constexpr(K < G) return drop_leaves(t, kumi::index_t<K> {});
      else if constexpr(is_group_remainder<K, T>)
      {
        // The inner group, as a sole top-level extent of the target kind : the parent's block
        // hierarchy and the flat-axis count (and so the indexing arity) are both preserved.
        constexpr std::size_t S = kumi::size_v<T>;
        using last              = kumi::element_t<S - 1, T>;
        return Target<__::as_dimension_v<last>>(get<S - 1>(t));
      }
      else
      {
        auto flat = kumi::flatten_all(t);
        return kumi::extract(flat, kumi::index_t<K> {}, kumi::index_t<total> {});
      }
    }

    // Drop K leaves and compute the remaining (inner) shape / stride as well-formed kwk objects.
    // The inner-group remainder (K == G) is already a well-formed sole-extent shape / stride from
    // `subview_renest` and is passed through : `as_shape` / `as_stride` would unwrap the sole
    // wrapper back to the bare group through the CTAD copy deduction guide (their `keep` branch
    // only fires when the group itself is nested), dropping the block level the nested walk reads.
    template<std::size_t K, kwk::concepts::shape Shape> constexpr auto inner_shape(Shape const& s)
    {
      auto r = subview_renest<K, kwk::shape_t>(s);
      if constexpr(is_group_remainder<K, Shape>) return r;
      else return kwk::as_shape(r);
    }
    template<std::size_t K, kwk::concepts::stride Stride>
    constexpr auto inner_stride(Stride const& s)
    {
      auto r = subview_renest<K, kwk::stride_t>(s);
      if constexpr(is_group_remainder<K, Stride>) return r;
      else return kwk::as_stride(r);
    }

    struct layout_id;

    // Recursively multiply every *leaf* stride by a factor, preserving the nesting structure.
    struct scale_stride_
    {
      template<typename V, typename F> static constexpr auto leaf(V const& v, F f)
      {
        if constexpr(kumi::concepts::product_type<V>) return scale_stride_::apply(v, f);
        else return v * f;
      }

      template<typename T, typename F> static constexpr auto apply(T const& s, F f)
      {
        return kumi::apply(
            [ & ](auto&&... e) { return kwk::stride {scale_stride_::leaf(e, f)...}; }, s);
      }

      template<typename T, typename F> constexpr auto operator()(T const& s, F f) const
      {
        return apply(s, f);
      }
    } inline constexpr scale_stride;

    // Recursively divide every *leaf* stride by a factor, preserving the nesting structure (the
    // inverse of `scale_stride`, used by the tiled divide `operator/`).
    struct unscale_stride_
    {
      template<typename V, typename F> static constexpr auto leaf(V const& v, F f)
      {
        if constexpr(kumi::concepts::product_type<V>) return unscale_stride_::apply(v, f);
        else return v / f;
      }

      template<typename T, typename F> static constexpr auto apply(T const& s, F f)
      {
        return kumi::apply(
            [ & ](auto&&... e) { return kwk::stride {unscale_stride_::leaf(e, f)...}; }, s);
      }

      template<typename T, typename F> constexpr auto operator()(T const& s, F f) const
      {
        return apply(s, f);
      }
    } inline constexpr unscale_stride;

    // Elementwise (Euclidean) remainder of `a`'s leaves by `b`'s leaves. `b` is broadcast: a single
    // leaf of `b` is applied against every leaf of `a`; otherwise the leaf counts must match. The
    // per-leaf remainder is a plain kumi map over the flattened leaves — the two-product form for
    // the matched arity, the one-product form against the broadcast divisor.
    template<kumi::concepts::product_type A, kumi::concepts::product_type B>
    constexpr auto leaf_remainder(A const& a, B const& b)
    {
      static constexpr auto nb_a = kumi::size_v<kumi::result::flatten_all_t<A>>;
      static constexpr auto nb_b = kumi::size_v<kumi::result::flatten_all_t<B>>;

      auto                  as   = kumi::flatten_all(a);
      auto                  bs   = kumi::flatten_all(b);

      if constexpr(nb_b == 1)
      {
        auto const b0 = get<0>(bs);
        return kumi::map([ &b0 ](auto const& leaf) { return leaf % b0; }, as);
      }
      else
      {
        static_assert(nb_a == nb_b,
                      "[KWK] - elementwise remainders require equal flat arity (or a single "
                      "broadcast divisor)");
        return kumi::map(
            [](auto const& a_leaf, auto const& b_leaf) { return a_leaf % b_leaf; }, as, bs);
      }
    }

    // One flat mode of a layout in plain values : an extent paired with its stride.
    struct compact_mode
    {
      kwk::config::size_type extent;
      kwk::config::size_type stride;
    };

    // Whether a (shape, stride) pair is a COMPACT mapping : the address map
    // `c -> sum_i c_i * stride_i` is a bijection onto `[0, size)`.
    //
    // `cosize == size` is only a NECESSARY condition (a span check) : it also holds for layouts
    // whose address map overlaps, leaves holes, or escapes the interval (shape {2,2,3} with
    // stride (3,2,3) has cosize 12 == size 12, yet the addresses overlap and 1,4,7,10 are
    // holes). The exact condition, checked mode by mode, no ordering needed : for every mode of
    // extent > 1 (the only modes that can move an address), the stride must equal the product
    // of the extents of all modes with a STRICTLY SMALLER stride, and no two such modes may
    // share a stride. That is the mixed-radix rule (strides 1, e0, e0*e1, ...) stated
    // order-freely : in a bijection the smallest active stride is 1, the next is the extent it
    // sweeps, and so on. A negative or zero stride can't equal a positive prefix product, so it
    // fails the very same condition.
    template<kwk::concepts::shape Shape, kwk::concepts::stride Stride>
    [[nodiscard]] constexpr bool compact_mapping(Shape const& shp, Stride const& strd) noexcept
    {
      using V          = kwk::config::size_type;
      auto const modes = kumi::map(
          [ & ](auto const& p)
          {
            return compact_mode {static_cast<V>(kumi::get<0>(p)), static_cast<V>(kumi::get<1>(p))};
          },
          kumi::zip(kumi::flatten_all(shp), kumi::flatten_all(strd)));

      return kumi::fold_left(
          [ & ](bool compact, compact_mode const& m)
          {
            if(!compact || m.extent <= 1) return compact;
            // The mixed-radix rule for this mode : its stride must be the product of the
            // extents of the modes sweeping coarser slots (strictly smaller stride), and no
            // other mode may share the stride (equal strides would map two coordinates to the
            // same slot).
            V    prefix = 1;
            auto same   = 0;
            kumi::for_each(
                [ & ](compact_mode const& o)
                {
                  if(o.extent <= 1) return;
                  if(o.stride < m.stride) prefix *= o.extent;
                  else if(o.stride == m.stride) ++same;
                },
                modes);
            return prefix == m.stride && same == 1;
          },
          modes,
          true);
    }
  }

  //====================================================================================================================
  /**
    @class layout_t
    @ingroup layout-utility
    @brief A pair of a shape and the stride that lays it out

    A layout describes how the elements of a `kwk::shape` are placed in a flat storage : the
    shape gives the extents, the stride gives the per-axis steps, and the cosize (the span of
    the underlying storage) follows from both. Layouts compose with an algebra of tensor
    products (`*`), block sums (`+` / `merge` / `&&`) and their inverses (`/`, `-`), a tiled
    remainder (`%`), and a flattening `coalesce` — the machinery behind tiled and blocked
    collections.

    @tparam Shape the shape of the layout.
    @tparam Stride the stride that lays the shape out.

    ## Example:
    @include doc/layout.cpp
  **/
  //====================================================================================================================
  template<kwk::concepts::shape Shape, kwk::concepts::stride Stride>
  struct layout_t
      : private __::self_property<layout_t<Shape, Stride>, __::layout_id>
      , private Shape
      , private Stride
  {
    // `shape()` / `stride()` are re-exported from `shape_t` / `stride_t` (the own-name members
    // those options already define), which cast `self` down to their own sub-object through
    // layout's *private* bases — hence the targeted friendship below.
    friend Shape;
    friend Stride;

    // The self_property backbone brings element_type/type/identifier_type/label_type/label()/
    // operator()(identifier). Shape and Stride inherit the same names, so re-export the mixin's
    // copies here to resolve the (otherwise ambiguous) name lookup across the three private bases.
    using typename __::self_property<layout_t<Shape, Stride>, __::layout_id>::element_type;
    using typename __::self_property<layout_t<Shape, Stride>, __::layout_id>::type;
    using typename __::self_property<layout_t<Shape, Stride>, __::layout_id>::identifier_type;
    using typename __::self_property<layout_t<Shape, Stride>, __::layout_id>::label_type;
    using __::self_property<layout_t<Shape, Stride>, __::layout_id>::label;
    using __::self_property<layout_t<Shape, Stride>, __::layout_id>::operator();

    using size_type   = kwk::config::size_type;

    //================================================================================================================
    /**
      @brief The shape this layout is responsible for.
    **/
    //================================================================================================================
    using shape_type  = Shape;

    //================================================================================================================
    /**
      @brief The stride this layout is responsible for.
    **/
    //================================================================================================================
    using stride_type = Stride;

    constexpr layout_t(Shape const& s, Stride const& st)
        : Shape(s)
        , Stride(st)
    {
    }

    // The shape and stride live in their dedicated bases; layout re-exports the members they
    // already define (`shape()`, `stride()`, `flat_ndim`), so they float up the inheritance chain.
    using Shape::flat_ndim;
    using Shape::shape;
    using Stride::stride;

    // Reached through its own name : returns the layout's own sub-object, never the enclosing
    // properties/collection object, even through the inheritance chain. The cast runs here (a
    // member of layout_t) so it can reach layout_t through the enclosing collection's *private*
    // bases.
    template<typename Self>
    [[nodiscard]] KWK_ABI constexpr decltype(auto) layout(this Self&& self) noexcept
    {
      using self_t = __::copy_cvref_t<Self, layout_t>;
      return std::forward_like<Self>(static_cast<self_t&>(self));
    }

    static constexpr size_type                ndim = flat_ndim;

    [[nodiscard]] KWK_ABI constexpr size_type size() const noexcept { return shape().size(); }

    // Byte size of the whole index space : the interval [0, cosize). Self-describing, so it lives
    // on the option itself like shape/stride/kind.
    [[nodiscard]] KWK_ABI constexpr size_type cosize() const noexcept
    {
      return stride().cosize(shape());
    }

    //================================================================================================================
    /**
      @brief Slice a layout with a set of slicers, one per dimension.

      Returns a tuple of (the origin of the sliced sub-view, the sliced layout) : the shape is
      reshaped and the stride restrided by the slicers, so the sub-view strides the same
      underlying storage over its own index domain.

      @tparam S the slicer types, one per dimension.
      @param s the slicers.
      @return a `kumi::tuple` of (position, `layout_t`) for the sliced sub-view.
    **/
    //================================================================================================================
    template<typename Self, kwk::concepts::slicer... S>
    constexpr auto operator[](this Self&& self, S&&... s) noexcept
    {
      auto       slicer   = kumi::tuple {to_slicer(s)...};

      auto const shp      = kwk::reshape(self.shape(), slicer);
      auto const strd     = kwk::restride(self.stride(), slicer);
      auto       position = kwk::origin(self.shape(), slicer);

      return kumi::tuple {
          position, kwk::layout_t {shp, strd}
      };
    }

    //================================================================================================================
    /**
      @brief Transform a layout according to a tiling scheme.

      @param t the tiler describing the tiling scheme.
      @return the tiled layout.
    **/
    //================================================================================================================
    template<typename Self, typename T, typename TShape, typename TStride>
    constexpr auto operator[](this Self&& self, kwk::tiler<T, TShape, TStride> const& t) noexcept
    {
      // Transform this layout according to the tiling scheme described by the tiler.
      return t.solver()(KWK_FWD(self), kwk::layout_t {TShape {}, TStride {}});
    }

    //================================================================================================================
    /**
      @brief Partially index a layout with a run of coordinates.

      Consumes one top-level mode per coordinate: with fewer coordinates than dimensions the
      result is the (consumed layout, remaining layout) split at the mode boundary; with exactly
      `ndim` coordinates the layout itself is returned.

      @tparam Self the layout's own type (value, lvalue or rvalue reference).
      @tparam Idxs the coordinate types (integral arithmetic values).
      @param self the layout to index.
      @return the layout itself with `ndim` coordinates, otherwise the (consumed, remaining)
              layout split.
    **/
    //================================================================================================================
    template<typename Self, kwk::concepts::integral_arithmetic_value... Idxs>
    constexpr auto operator[](this Self&& self, Idxs...) noexcept
    {
      constexpr auto N     = kumi::index<sizeof...(Idxs)>;
      constexpr auto split = kumi::concepts::product_type<kumi::element_t<0, Shape>> ? 1 : N;

      if constexpr(N == ndim) return self;
      else if constexpr(N < ndim)
      {
        auto [ shl, shr ] = kumi::split(self.shape(), kumi::index<split>);
        auto [ stl, str ] = kumi::split(self.stride(), kumi::index<split>);
        return kumi::tuple {
            kwk::layout_t {shl, stl},
             kwk::layout_t {shr, str}
        };
      }
      else
        static_assert(N > ndim,
                      "[KWK] - The number of indices does not match the number of dimensions");
    }

    //================================================================================================================
    /**
      @brief Block-diagonal direct sum of two layouts.

      The result is a *nested* layout with two top-level blocks: the first holds `lhs` (with its
      own stride, offset 0) and the second holds `rhs` (with its own stride, laid out right after
      `lhs`). Nesting is preserved verbatim: each factor remains a genuine block. `merge` and
      `&&` produce the same structure.

      Example: `A` = 2x3 (stride `(3,1)`), `B` = 4x5 (stride `(5,1)`).
      `A + B` shape is `{ {2,3}, {4,5} }`, stride `{ {3,1}, {5,1} }`.

      @param lhs the leading block.
      @param rhs the trailing block.
      @return the two-block nested layout.
    **/
    //================================================================================================================
    template<typename OtherShape, typename OtherStride>
    friend constexpr auto operator+(layout_t const&                          lhs,
                                    layout_t<OtherShape, OtherStride> const& rhs) noexcept
    {
      return kwk::layout_t {
          kwk::shape { lhs.shape(),  rhs.shape()},
           kwk::stride {lhs.stride(), rhs.stride()}
      };
    }

    //================================================================================================================
    /**
      @brief Inverse of the block-diagonal direct sum.

      Given `C == A + B` (a two-block nested layout), `C - B` strips the trailing (second) block
      `B` and returns the leading block `A`. This is the algebraic inverse of `+` on the left
      operand: `(A + B) - B == A`.

      @param lhs the two-block layout.
      @param rhs the trailing block to strip (selects the overload only).
      @return the leading block of `lhs`.
    **/
    //================================================================================================================
    template<typename OtherShape, typename OtherStride>
    friend constexpr auto operator-(layout_t const&                          lhs,
                                    layout_t<OtherShape, OtherStride> const& rhs) noexcept
    {
      (void)rhs; // `rhs` only selects the overload; the trailing block is always stripped.
      auto [ shl, shr ]  = kumi::split(lhs.shape(), kumi::index<1>);
      auto [ stl, str_ ] = kumi::split(lhs.stride(), kumi::index<1>);
      return kwk::layout_t {as_shape(shl), as_stride(stl)};
    }

    //================================================================================================================
    /**
      @brief Tensor (direct) product of two layouts.

      The result is the layout of the cartesian (tensor) product of the two index spaces, keeping
      both factors as nested blocks: `shape(A * B) = { shape(A), shape(B) }` and `stride(A * B) =
      { stride(A) * size(B), stride(B) }`. `B` is the *minor* (inner, higher-frequency) block —
      matching the matrix-Kronecker convention where each element of `A` expands to a scaled copy
      of `B` — while `A`'s modes are scaled so one step of `A` sweeps an entire `B` block. Unlike
      the previous pairwise map (which required equal ranks and produced a malformed,
      non-contiguous result), this generalizes to arbitrary ranks and yields a contiguous layout
      when both factors are contiguous.

      Example: `A` = 2x3 (stride `(3,1)`), `B` = 4x5 (stride `(5,1)`), `size(B) == 20`.
      `A * B` shape is `{ {2,3}, {4,5} }`, stride `{ {60,20}, {5,1} }`; `cosize == 120 == size`.

      @param lhs the major (outer) factor.
      @param rhs the minor (inner) factor.
      @return the tensor-product layout.
    **/
    //================================================================================================================
    template<typename OtherShape, typename OtherStride>
    friend constexpr auto operator*(layout_t const&                          lhs,
                                    layout_t<OtherShape, OtherStride> const& rhs) noexcept
    {
      auto const block = kumi::prod(kumi::flatten_all(rhs.shape()), fixed<1>);
      auto       shp   = kwk::shape {lhs.shape(), rhs.shape()};
      auto       strd  = kwk::stride {__::scale_stride(lhs.stride(), block), rhs.stride()};
      return kwk::layout_t {shp, strd};
    }

    //================================================================================================================
    /**
      @brief Tiled divide, algebraic inverse of the tensor product `*`.

      Given `C == A * B` (a two-block tensor product) and the minor (inner) block `B`, `C / B`
      recovers the coarse block `A`: it strips the trailing `B` block and divides `A`'s stride
      back down by `size(B)`.
      `(C / B) * B == C` and, when `C == A * B`, `C / B == A`.
      Example: `(A * B) / B` recovers `A` (2x3, stride `(3,1)`).

      @param lhs the two-block tensor product.
      @param rhs the minor block to divide out.
      @return the recovered coarse block.
    **/
    //================================================================================================================
    template<typename OtherShape, typename OtherStride>
    friend constexpr auto operator/(layout_t const&                          lhs,
                                    layout_t<OtherShape, OtherStride> const& rhs) noexcept
    {
      auto [ cshl, cshr ] = kumi::split(lhs.shape(), kumi::index<1>);
      auto [ cstl, cstr ] = kumi::split(lhs.stride(), kumi::index<1>);

      auto const block    = kumi::prod(kumi::flatten_all(rhs.shape()), fixed<1>);
      auto       ashp     = as_shape(cshl);
      auto       astr     = __::unscale_stride(as_stride(cstl), block);
      return kwk::layout_t {ashp, astr};
    }

    //================================================================================================================
    /**
      @brief Shape remainder / complement (leftover after tiling).

      Returns the layout of what remains of `lhs`'s index space once it has been tiled by `rhs`:
      the result shape is the elementwise (Euclidean) remainder of `lhs`'s leaves modulo `rhs`'s
      leaves (`rhs` is broadcast when it has a single mode), and the result stride keeps `lhs`'s
      own strides so the leftover elements stay at their memory positions. The result is flat (the
      leftover is a residual, not a tile).

      Example: a 1D layout of 10 tiled by blocks of 3 leaves `10 % 3 == 1` element.

      @param lhs the tiled layout.
      @param rhs the tile.
      @return the flat leftover layout.
    **/
    //================================================================================================================
    template<typename OtherShape, typename OtherStride>
    friend constexpr auto operator%(layout_t const&                          lhs,
                                    layout_t<OtherShape, OtherStride> const& rhs) noexcept
    {
      auto shp  = __::leaf_remainder(lhs.shape(), rhs.shape());
      auto strd = kumi::flatten_all(lhs.stride());
      return kwk::layout_t {as_shape(shp), as_stride(strd)};
    }

    //================================================================================================================
    /**
      @brief Blocked (logical) composition of two layouts.

      `merge(A, B)`, equivalently `A && B`, builds the nested two-block layout `{ shape(A),
      shape(B) }` with stride
      `{ stride(A), stride(B) }` — the same structure as the block-diagonal sum. It is the "make
      both a shape and a stride out of the two factors" build: each factor keeps its own
      (unscaled) extent and stride.

      @param lhs the leading block.
      @param rhs the trailing block.
      @return the two-block nested layout.
    **/
    //================================================================================================================
    template<typename OtherShape, typename OtherStride>
    friend constexpr auto merge(layout_t const&                          lhs,
                                layout_t<OtherShape, OtherStride> const& rhs) noexcept
    {
      return kwk::layout_t {
          kwk::shape { lhs.shape(),  rhs.shape()},
           kwk::stride {lhs.stride(), rhs.stride()}
      };
    }

    //================================================================================================================
    /**
      @brief Blocked (logical) composition, alias of `merge(A, B) == A && B` (see `merge`).
    **/
    //================================================================================================================
    template<typename OtherShape, typename OtherStride>
    friend constexpr auto operator&&(layout_t const&                          lhs,
                                     layout_t<OtherShape, OtherStride> const& rhs) noexcept
    {
      return merge(lhs, rhs);
    }

    //================================================================================================================
    /**
      @brief Concatenation (disjoint union of modes).

      `A || B` concatenates the modes of both factors into a single (flat) shape and stride,
      preserving each factor's internal nesting. Unlike the tensor product `*`, no stride is
      scaled: the modes of `A` and `B` are simply juxtaposed. Example: `A` = 2x3 (stride `(3,1)`),
      `B` = 4x5 (stride `(5,1)`): `A || B` shape is `(2,3,4,5)`, stride
      `(3,1,5,1)`.

      @param lhs the leading factor.
      @param rhs the trailing factor.
      @return the concatenated flat layout.
    **/
    //================================================================================================================
    template<typename OtherShape, typename OtherStride>
    friend constexpr auto operator||(layout_t const&                          lhs,
                                     layout_t<OtherShape, OtherStride> const& rhs) noexcept
    {
      return kwk::layout_t {as_shape(kumi::cat(lhs.shape(), rhs.shape())),
                            as_stride(kumi::cat(lhs.stride(), rhs.stride()))};
    }

    //================================================================================================================
    /**
      @brief Coalesce (flatten) : merge all modes into a single flat shape/stride pair, dropping
      nesting.

      @return the flat layout, one mode per leaf.
    **/
    //================================================================================================================
    constexpr auto coalesce() const noexcept
    {
      return kwk::layout_t {as_shape(kumi::flatten_all(shape())),
                            as_stride(kumi::flatten_all(stride()))};
    }

    //================================================================================================================
    /**
      @brief Unary `*` is a synonym for `coalesce` (flatten the nested structure).

      @return the flat layout, one mode per leaf.
    **/
    //================================================================================================================
    constexpr auto operator*() const noexcept { return coalesce(); }

    template<typename CharT, typename Traits>
    friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                         layout_t const& s) noexcept
    {
      return os << s.shape() << " : " << s.stride();
    }
  };

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Alias for the layout type (natural name of the property)
  **/
  //====================================================================================================================
  template<kwk::concepts::shape Shape, kwk::concepts::stride Stride>
  using layout = layout_t<Shape, Stride>;

  template<kwk::concepts::shape Shape, kwk::concepts::stride Stride>
  layout_t(Shape&&, Stride&&)
      -> layout_t<std::unwrap_ref_decay_t<Shape>, std::unwrap_ref_decay_t<Stride>>;

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Builds a layout from an explicit shape and stride.

    @param s the shape.
    @param st the stride.
    @return the `layout_t` pairing `s` with `st`.
  **/
  //====================================================================================================================
  template<kwk::concepts::shape Shp, kwk::concepts::stride Str>
  constexpr auto make_layout(Shp const& s, Str const& st) noexcept
  {
    return kwk::layout_t {s, st};
  }

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Builds a layout from a shape and a compile-time storage order.

    The stride is computed canonically from the shape for the given storage order (see
    `to_stride`).

    @param s the shape.
    @param o the storage order option.
    @return the `layout_t` pairing `s` with its canonical stride.
  **/
  //====================================================================================================================
  template<kwk::concepts::shape Shp, typename Opt>
  constexpr auto make_layout(Shp const& s, Opt const& o) noexcept
  {
    return kwk::layout_t {s, kwk::to_stride(s, o)};
  }

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Checks whether a layout is compact (its address map is a bijection onto `[0, size())`).

    A layout is *compact* when its stride packs the whole index space into a contiguous interval
    with no gaps and no overlap : the address map `c -> sum_i c_i * stride_i` is a bijection onto
    `[0, size())`. This is the canonical CuTe meaning: a compact layout needs \[0, size) as its
    storage extent and can be stored in a plain `size()`-element buffer.

    `cosize() == size()` alone is only a NECESSARY condition (a span check) : it also holds for
    layouts whose address map overlaps, leaves holes, or escapes the interval (shape `{2,2,3}` with
    stride `(3,2,3)` has `cosize == size == 12`, yet the addresses overlap and leave holes). The
    check is the mixed-radix rule, stated mode by mode : for every mode of extent greater than 1,
    the stride must equal the product of the extents of all modes with a strictly smaller stride
    (and no two such modes may share a stride) — which is exactly `1, e0, e0*e1, ...` once the
    modes are ordered by stride.

    For fully-static layouts the result is a compile-time constant and `is_compact` is usable in
    constant expressions (`static_assert(kwk::is_compact(L))`); for layouts with dynamic (runtime)
    extents the check is evaluated on the runtime values.

    ## Example
        auto row = kwk::make_layout(kwk::shape{2_c, 3_c}, kwk::row_major_order);  // stride (3,1)
        static_assert(kwk::is_compact(row));      // a permutation of the contiguous layout
        bool ok = kwk::is_compact(a_gapped_layout);  // runtime check

    @tparam Shape type of the layout's shape
    @tparam Stride type of the layout's stride
    @param t the layout to analyse
    @return `true` if the address map is a bijection onto `[0, t.size())`
  **/
  //====================================================================================================================
  template<kwk::concepts::shape Shape, kwk::concepts::stride Stride>
  [[nodiscard]] constexpr bool is_compact(layout_t<Shape, Stride> const& t) noexcept
  {
    return __::compact_mapping(t.shape(), t.stride());
  }
}
