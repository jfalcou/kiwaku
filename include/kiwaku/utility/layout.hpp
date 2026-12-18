//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/detail/identifiers.hpp>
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

    No storage order is stored here : a compile-time permutation, always retrievable from above.

    ## Example:
    @include doc/layout.cpp
  **/
  //====================================================================================================================

  //====================================================================================================================
  /**
    @defgroup kiwaku_developer_layout Layouts
    @brief Classes of a layout and functions flattening a nested shape or a nested record

    A [layout](@ref kwk_dev_layout) is the pair of the [shape and the stride](@ref kwk_dev_extents)
    of a collection. Its axes and its storage order are components of the collection too.

    The classes are the layout, the tuple that stores extents or steps, the axes, and the axis
    mappings of a storage order.

    The functions are of three kinds:
    - the shape and the stride that a partial index leaves are computed from those of a collection.
    - every step of a stride is multiplied or divided by a factor.
    - a nested shape or a nested [record](@ref kwk_dev_record) is flattened to its leaves.
  **/
  //====================================================================================================================

  namespace __
  {
    // Drop K leaves from the front, preserving the nested structure of the remainder : the
    // inner group's nesting survives when outer extents remain.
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

    // The flat-axis count of `T`'s last top-level product group (the inner group) : 0 when `T` is
    // flat or its last top-level extent is a scalar.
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
    // is the inner group, kept as a sole top-level extent (its block level preserved).
    template<std::size_t K, kumi::concepts::product_type T>
    inline constexpr bool is_group_remainder =
        (inner_group_ndim<T> > 0) &&
        (K == kumi::size_v<kumi::result::flatten_all_t<T>> - inner_group_ndim<T>);

    // After consuming K flat leaves, the sub-view is re-nested against the parent's inner-group
    // boundary : K < G keeps the remainder nested, K == G the inner group alone, K > G is flat.
    template<std::size_t K, template<auto...> class Target, kumi::concepts::product_type T>
    constexpr auto subview_renest(T const& t)
    {
      using flat_t                = kumi::result::flatten_all_t<T>;
      constexpr std::size_t total = kumi::size_v<flat_t>;
      constexpr std::size_t G     = total - inner_group_ndim<T>;
      if constexpr(K < G) return drop_leaves(t, kumi::index_t<K> {});
      else if constexpr(is_group_remainder<K, T>)
      {
        // The inner group as a sole top-level extent : the parent's block hierarchy and the
        // flat-axis count (indexing arity) are preserved.
        constexpr std::size_t S = kumi::size_v<T>;
        using last              = kumi::element_t<S - 1, T>;
        return Target<as_dimension_v<last>>(get<S - 1>(t));
      }
      else
      {
        auto flat = kumi::flatten_all(t);
        return kumi::extract(flat, kumi::index_t<K> {}, kumi::index_t<total> {});
      }
    }

    //! @ingroup kiwaku_developer_layout
    //! @brief The number of flat axes before the dimension `I` of a nested shape
    template<typename T, std::size_t I>
    inline constexpr std::size_t leading_rank_v = []<std::size_t... J>(std::index_sequence<J...>)
    {
      return (std::size_t {0} + ... +
              kumi::size_v<kumi::result::flatten_all_t<kumi::tuple<kumi::element_t<J, T>>>>);
    }(std::make_index_sequence<I> {});

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_layout
      @brief Computes the shape that a partial index of a collection leaves

      The first `K` flat extents are removed. When the final top-level extent of `s` is nested, the
      result depends on the extents that remain:
        - with extents before the nested extent, the result keeps the nesting of `s`.
        - with the whole nested extent alone, the result has it as its single top-level extent.
        - with a part of the nested extent, the result is flat.

      @tparam K the number of indices, each of which removes a flat extent.
      @param s the shape of the collection.
      @return the shape of the elements that the partial index selects.
    **/
    //==================================================================================================================
    template<std::size_t K, kwk::concepts::shape Shape> constexpr auto inner_shape(Shape const& s)
    {
      auto r = subview_renest<K, __::shape_t>(s);
      if constexpr(is_group_remainder<K, Shape>) return r;
      else return kwk::as_shape(r);
    }

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_layout
      @brief Computes the stride that a partial index of a collection leaves

      The first `K` flat steps are removed. When the final top-level step of `s` is nested, the
      result depends on the steps that remain:
        - with steps before the nested step, the result keeps the nesting of `s`.
        - with the whole nested step alone, the result has it as its single top-level step.
        - with a part of the nested step, the result is flat.

      @tparam K the number of indices, each of which removes a flat step.
      @param s the stride of the collection.
      @return the stride of the elements that the partial index selects.
    **/
    //==================================================================================================================
    template<std::size_t K, kwk::concepts::stride Stride>
    constexpr auto inner_stride(Stride const& s)
    {
      auto r = subview_renest<K, __::stride_t>(s);
      if constexpr(is_group_remainder<K, Stride>) return r;
      else return kwk::as_stride(r);
    }

    //==================================================================================================================
    /**
      @var scale_stride
      @ingroup kiwaku_developer_layout
      @brief Multiplies every step of a stride by a factor and keeps its nesting

      The tensor product `A * B` of two layouts calls `scale_stride(s, f)` with the stride of `A`
      and the number of elements of `B`.
    **/
    //==================================================================================================================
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
            [ & ](auto&&... e) { return kwk::__::stride_t {scale_stride_::leaf(e, f)...}; }, s);
      }

      template<typename T, typename F> constexpr auto operator()(T const& s, F f) const
      {
        return apply(s, f);
      }
    } inline constexpr scale_stride;

    //==================================================================================================================
    /**
      @var unscale_stride
      @ingroup kiwaku_developer_layout
      @brief Divides every step of a stride by a factor and keeps its nesting

      The division `A / B` of two layouts calls `unscale_stride(s, f)` with the first block of the
      stride of `A` and the number of elements of `B`.
    **/
    //==================================================================================================================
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
            [ & ](auto&&... e) { return kwk::__::stride_t {unscale_stride_::leaf(e, f)...}; }, s);
      }

      template<typename T, typename F> constexpr auto operator()(T const& s, F f) const
      {
        return apply(s, f);
      }
    } inline constexpr unscale_stride;

    // Elementwise (Euclidean) remainder of `a`'s leaves by `b`'s leaves : `b` broadcast from a
    // single leaf, else the leaf counts must match.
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
                      "[KIWAKU] - elementwise remainders require equal flat arity (or a single "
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

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_layout
      @brief Whether a shape and a stride form a compact layout

      A layout is compact when its positions map one to one onto the slots 0 to `size() - 1`. The
      function tests two conditions on each flat axis whose extent is above 1:
        - its step is the product of the extents above 1 of the axes with a smaller step.
        - no other axis whose extent is above 1 has the same step.

      @param shp the shape of the layout.
      @param strd the stride of the layout.
      @return `true` when every tested axis satisfies both conditions.
    **/
    //==================================================================================================================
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
            // The mixed-radix rule for this mode : stride = the product of the coarser extents'
            // sizes, no two modes sharing a stride.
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

  namespace __
  {
    //====================================================================================================================
    /**
      @class layout_t
      @ingroup layout-utility kiwaku_developer_layout
      @brief A pair of a shape and the stride that lays it out

      A layout places elements in flat storage, strided per-axis; its cosize is the span both imply.

      @tparam Shape the shape of the layout.
      @tparam Stride the stride that lays the shape out.

      ## Example:
      @include doc/layout.cpp
    **/
    //====================================================================================================================
    template<kwk::concepts::shape Shape, kwk::concepts::stride Stride>
    struct KIWAKU_STRUCT_ABI layout_t
        : private __::self_property<layout_t<Shape, Stride>, __::layout_id>
        , private Shape
        , private Stride
    {
      // `shape()` / `stride()` are re-exported from their own bases, which cast down through
      // layout's private bases — hence the targeted friendship.
      friend Shape;
      friend Stride;

      // Re-export the self_property backbone's own-name members : the private bases would otherwise
      // make the lookup ambiguous.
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

      // Re-export members their dedicated bases already define (`shape()`, `stride()`,
      // `flat_ndim`), which float up the inheritance chain.
      using Shape::flat_ndim;
      using Shape::shape;
      using Stride::stride;

      // Returns the layout's own sub-object (never an enclosing object) : the cast runs here so it
      // can reach layout_t through the enclosing collection's *private* bases.
      template<typename Self>
      [[nodiscard]] KIWAKU_ABI constexpr decltype(auto) layout(this Self&& self) noexcept
      {
        using self_t = __::copy_cvref_t<Self, layout_t>;
        return kwk::__::forward_like<Self>(static_cast<self_t&>(self));
      }

      static constexpr size_type                   ndim = flat_ndim;

      [[nodiscard]] KIWAKU_ABI constexpr size_type size() const noexcept { return shape().size(); }

      // Span of the underlying storage : the interval [0, cosize).
      [[nodiscard]] KIWAKU_ABI constexpr size_type cosize() const noexcept
      {
        return stride().cosize(shape());
      }

      //================================================================================================================
      /**
        @brief Slice a layout with a set of slicers, one per dimension.

        Returns (origin, sliced layout) : the slicers reshape the shape and restride the stride, so
        the sub-view strides the same underlying storage.

        @tparam S the slicer types, one per dimension.
        @param s the slicers.
        @return a `kumi::tuple` of (position, `layout_t`) for the sliced sub-view.
      **/
      //================================================================================================================
      template<typename Self, kwk::concepts::slicer... S>
        requires(!(... && __::is_index_v<S>))
      constexpr auto operator[](this Self&& self,
                                S&&... s) noexcept((... && __::is_nothrow_slicer_v<S>))
      {
        auto       slicer   = kumi::tuple {kwk::to_slicer(s)...};

        auto const shp      = kwk::reshape(self.shape(), slicer);
        auto const strd     = kwk::restride(self.stride(), __::stepped(self.shape(), slicer));
        auto       position = kwk::origin(self.shape(), slicer);

        return kumi::tuple {
            position, __::layout_t {shp, strd}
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
        return t.solver()(KIWAKU_FWD(self), __::layout_t {TShape {}, TStride {}});
      }

      //================================================================================================================
      /**
        @brief Partially index a layout with a run of coordinates.

        Consumes one top-level mode per coordinate : fewer than `ndim` yields the (consumed,
        remaining) split at the mode boundary, exactly `ndim` the layout itself.

        @tparam Self the layout's own type (value, lvalue or rvalue reference).
        @tparam Idxs the coordinate types (integral arithmetic values).
        @param self the layout to index.
        @return the layout with `ndim` coordinates, else the (consumed, remaining) split.
      **/
      //================================================================================================================
      template<typename Self, kwk::concepts::integral_arithmetic_value... Idxs>
        requires(... && __::is_index_v<Idxs>)
      constexpr auto operator[](this Self&& self, Idxs...) noexcept
      {
        constexpr auto N     = kumi::index<sizeof...(Idxs)>;
        constexpr auto split = kumi::concepts::product_type<kumi::element_t<0, Shape>> ? 1 : N;

        if constexpr(N == ndim) return self;
        else if constexpr(N < ndim)
        {
          auto [ shl, shr ] = kumi::split(self.shape(), kumi::index<split>);
          auto [ ssl, ssr ] = kumi::split(self.stride(), kumi::index<split>);
          return kumi::tuple {
              __::layout_t {shl, ssl},
               __::layout_t {shr, ssr}
          };
        }
        else
          static_assert(N > ndim,
                        "[KIWAKU] - The number of indices does not match the number of dimensions");
      }

      //================================================================================================================
      /**
        @brief Block-diagonal direct sum of two layouts.

        Two top-level blocks : `lhs` at offset 0, `rhs` right after, each a genuine block with its
        nesting preserved, as with `merge` / `&&`.

        @param lhs the leading block.
        @param rhs the trailing block.
        @return the two-block nested layout.
      **/
      //================================================================================================================
      template<typename OtherShape, typename OtherStride>
      friend constexpr auto operator+(layout_t const&                          lhs,
                                      layout_t<OtherShape, OtherStride> const& rhs) noexcept
      {
        return __::layout_t {
            kwk::__::shape_t { lhs.shape(),  rhs.shape()},
            kwk::__::stride_t {lhs.stride(), rhs.stride()}
        };
      }

      //================================================================================================================
      /**
        @brief Inverse of the block-diagonal direct sum.

        Given `C == A + B`, `C - B` strips the trailing (second) block and returns the leading
        one : the algebraic inverse of `+`, `(A + B) - B == A`.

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
        return __::layout_t {as_shape(shl), as_stride(stl)};
      }

      //================================================================================================================
      /**
        @brief Tensor (direct) product of two layouts.

        `B` is the minor (Kronecker) factor : one step of `A` sweeps an entire `B` block, so the
        result is contiguous when both factors are.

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
        auto       shp   = kwk::__::shape_t {lhs.shape(), rhs.shape()};
        auto       strd  = kwk::__::stride_t {__::scale_stride(lhs.stride(), block), rhs.stride()};
        return __::layout_t {shp, strd};
      }

      //================================================================================================================
      /**
        @brief Tiled divide, algebraic inverse of the tensor product `*`.

        Given `C == A * B`, strips the trailing block and divides the coarse stride back down by
        `size(B)`, recovering `A`.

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
        return __::layout_t {ashp, astr};
      }

      //================================================================================================================
      /**
        @brief Shape remainder / complement (leftover after tiling).

        The shape is the elementwise (Euclidean) remainder of the leaves (`rhs` broadcast from a
        single mode); the stride keeps `lhs`'s own, so leftovers stay at their memory positions.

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
        return __::layout_t {as_shape(shp), as_stride(strd)};
      }

      //================================================================================================================
      /**
        @brief Blocked (logical) composition of two layouts.

        Nested two-block layout : each factor keeps its own (unscaled) extent and stride — the
        same structure as the block-diagonal sum.

        @param lhs the leading block.
        @param rhs the trailing block.
        @return the two-block nested layout.
      **/
      //================================================================================================================
      template<typename OtherShape, typename OtherStride>
      friend constexpr auto merge(layout_t const&                          lhs,
                                  layout_t<OtherShape, OtherStride> const& rhs) noexcept
      {
        return __::layout_t {
            kwk::__::shape_t { lhs.shape(),  rhs.shape()},
            kwk::__::stride_t {lhs.stride(), rhs.stride()}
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

        Concatenates the modes into a single flat shape/stride, preserving internal nesting : no
        stride is scaled (unlike the tensor product `*`).

        @param lhs the leading factor.
        @param rhs the trailing factor.
        @return the concatenated flat layout.
      **/
      //================================================================================================================
      template<typename OtherShape, typename OtherStride>
      friend constexpr auto operator||(layout_t const&                          lhs,
                                       layout_t<OtherShape, OtherStride> const& rhs) noexcept
      {
        return __::layout_t {as_shape(kumi::cat(lhs.shape(), rhs.shape())),
                             as_stride(kumi::cat(lhs.stride(), rhs.stride()))};
      }

      //================================================================================================================
      /**
        @brief Coalesce (flatten) : merge all modes into one flat shape/stride pair, dropping
      nesting.
        @return the flat layout, one mode per leaf.
      **/
      //================================================================================================================
      constexpr auto coalesce() const noexcept
      {
        return __::layout_t {as_shape(kumi::flatten_all(shape())),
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
    template<kwk::concepts::shape Shape, kwk::concepts::stride Stride>
    layout_t(Shape&&, Stride&&)
        -> layout_t<std::unwrap_ref_decay_t<Shape>, std::unwrap_ref_decay_t<Stride>>;
  } // namespace __

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Alias for the layout type (natural name of the property)
  **/
  //====================================================================================================================
  template<kwk::concepts::shape Shape, kwk::concepts::stride Stride>
  using layout = __::layout_t<Shape, Stride>;

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Builds a layout from an explicit shape and stride.

    @param s the shape.
    @param st the stride.
    @return the `layout` pairing `s` with `st`.
  **/
  //====================================================================================================================
  template<kwk::concepts::shape Shp, kwk::concepts::stride Str>
  constexpr auto make_layout(Shp const& s, Str const& st) noexcept
  {
    return kwk::layout {s, st};
  }

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Builds a layout from a shape and a compile-time storage order.

    The stride is computed canonically from the shape for the given storage order (see
    `to_stride`).

    @param s the shape.
    @param o the storage order option.
    @return the `layout` pairing `s` with its canonical stride.
  **/
  //====================================================================================================================
  template<kwk::concepts::shape Shp, typename Opt>
  constexpr auto make_layout(Shp const& s, Opt const& o) noexcept
  {
    return kwk::layout {s, kwk::to_stride(s, o)};
  }

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Checks whether a layout is compact (its address map is a bijection onto `[0, size())`).

    The mixed-radix rule : each mode of extent > 1 has a stride equal to the product of the
    extents of all modes with strictly smaller strides, and no two modes share a stride.

    @tparam Shape type of the layout's shape
    @tparam Stride type of the layout's stride
    @param t the layout to analyse
    @return `true` if the address map is a bijection onto `[0, t.size())`
  **/
  //====================================================================================================================
  template<kwk::concepts::shape Shape, kwk::concepts::stride Stride>
  [[nodiscard]] constexpr bool is_compact(layout<Shape, Stride> const& t) noexcept
  {
    return __::compact_mapping(t.shape(), t.stride());
  }
}
