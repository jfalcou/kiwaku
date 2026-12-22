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
#include <kiwaku/utility/layout/axis.hpp>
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

    A layout contains no storage order, which a collection keeps as a component of its own.

    ## Example:
    @include doc/layout.cpp
  **/
  //====================================================================================================================

  //====================================================================================================================
  /**
    @defgroup kiwaku_developer_layout Layouts
    @brief Layout and axis classes, and functions on nested shapes and records

    A [layout](@ref kwk_dev_layout) pairs the [shape and the stride](@ref kwk_dev_extents) of a
    collection. The collection's axes and storage order are components separate from its layout.

    The layout implementation consists of:
    - the layout class with its identifier, and a function to test whether a layout is compact.
    - axis classes, together with the axis mapping that each storage order uses.
    - a tuple that stores extents or steps, and the stored form of each extent.
    - the shape and the stride left by a partial index, and the first flat axis of a top-level
      extent.
    - the scaling of a stride by a factor, and its nesting.
    - the leaves or fields of a [record](@ref kwk_dev_record), and a function to nest a flat tuple
      of leaves as its record is nested.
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

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_layout
      @brief The number of flat axes before the dimension `I` of a nested shape

      A [nested extent](@ref kwk_dev_extents_nested) of a shape counts for as many flat axes as it
      has flat extents, so the top-level extent `I` is not always the flat axis `I`. A collection's
      [slicing subscript](@ref kwk_dev_collection_slice) uses the trait when its argument `I` is an
      index and another argument is a slicer. Since the accessor computes one coordinate per flat
      axis, the subscript takes the coordinate of the flat axis `leading_rank_v<T, I>` as the
      coordinate of the index, and stores it in an `index_slicer`.

      @tparam T the type of the shape.
      @tparam I the index of a top-level extent in the shape.

      ## Example:
      @snippet{trimleft} doc/developer/layout_internals.cpp leading_rank_v
    **/
    //==================================================================================================================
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

      A [partial index](@ref kwk_dev_collection_partial) has fewer indices than the collection has
      flat axes, and returns a view of the elements it selects. The collection gives this shape to
      the view.

      The first `K` flat extents are removed, and the result's nesting depends on the extents that
      remain:
        - when the last top-level extent is not nested, or when extents remain before it, the
          result keeps the nesting of `s`. Only a nested extent that loses some of its extents
          changes, and the extents it keeps become top-level extents.
        - when the last top-level extent is nested and every extent before it is removed, the
          result has it as its single top-level extent.
        - when some extents of a nested last top-level extent are removed too, the result is flat.

      @tparam K the number of indices, each of which removes a flat extent.
      @param s the shape of the collection.
      @return the shape of the elements that the partial index selects.

      ## Example:
      @snippet{trimleft} doc/developer/layout_internals.cpp inner_shape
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

      A [partial index](@ref kwk_dev_collection_partial) has fewer indices than the collection has
      flat axes, and returns a view of the elements it selects. The collection gives this stride
      to the view.

      The first `K` flat steps are removed, and the result's nesting depends on the steps that
      remain:
        - when the last top-level step is not nested, or when steps remain before it, the result
          keeps the nesting of `s`. Only a nested step that loses some of its steps changes, and
          the steps it keeps become top-level steps.
        - when the last top-level step is nested and every step before it is removed, the result
          has it as its single top-level step.
        - when some steps of a nested last top-level step are removed too, the result is flat.

      @tparam K the number of indices, each of which removes a flat step.
      @param s the stride of the collection.
      @return the stride of the elements that the partial index selects.

      ## Example:
      @snippet{trimleft} doc/developer/layout_internals.cpp inner_stride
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

      `scale_stride(s, f)` returns a stride with the nesting of `s`, in which each step is the
      step of `s` times `f`. The tensor product `A * B` of two layouts calls `scale_stride(s, f)`
      with the stride of `A` and the number of elements of `B`. In the product, two neighbors
      along an axis of `A` are then `f` times as many slots apart as in `A`.

      ## Example:
      @snippet{trimleft} doc/developer/layout_internals.cpp scale_stride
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

      `unscale_stride(s, f)` returns a stride with the nesting of `s`, in which each step is the
      step of `s` divided by `f` with C++ integer division. The division `C / B` of two
      layouts calls `unscale_stride(s, f)` with the first top-level element of the stride of `C`
      and the number of elements of `B`. When `C` is the tensor product `A * B`, this element is
      the stride of `A` scaled by `scale_stride`, so `C / B` has the stride of `A`.

      ## Example:
      @snippet{trimleft} doc/developer/layout_internals.cpp unscale_stride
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
      @brief Tests whether a shape and a stride form a compact layout

      A layout is compact when its positions map one to one onto the slots 0 to `size() - 1`. The
      function tests two conditions on each flat axis whose extent is above 1:
        - its step is the product of the extents above 1 of the axes with a smaller step.
        - no other axis whose extent is above 1 has the same step.

      `kwk::is_compact` calls the function with the shape and the stride of a layout.

      @param shp the shape of the layout.
      @param strd the stride of the layout.
      @return `true` when every tested axis satisfies both conditions.

      ## Example:
      @snippet{trimleft} doc/developer/layout_internals.cpp compact_mapping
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
      @brief Pair of the shape and the stride that place a collection's positions in memory

      Each position in the shape has a slot in memory. On each flat axis, a position's coordinate
      is multiplied by that axis's step, and the slot is the sum of these products.

      Every collection has a layout, which the [builder](@ref kwk_dev_builder) constructs. A
      collection's [accessor](@ref kwk_dev_accessor) computes a position's slot from `shape()`
      and `stride()`, while no layout member computes a slot.

      The class has three private bases:
      - `Shape`.
      - `Stride`.
      - a `kwk::__::self_property` whose identifier is `kwk::__::layout_id`.

      Like shapes and strides, the class is declared with `KIWAKU_STRUCT_ABI`. A layout stores
      what its shape and its stride store, without any storage order or offset.

      The only constructor takes a shape and a stride, and does not check that the extent count
      matches the step count. When it builds a collection, the builder rejects a shape whose
      extent count differs from the stride's step count.

      `kwk::layout<Shape, Stride>` is an alias of the class.

      The trait `kwk::layout_t<T>` is a separate template from this class. It gives the layout
      type of a collection type `T`.

      @tparam Shape the layout's shape type.
      @tparam Stride the layout's stride type.

      ## Example:
      @snippet{trimleft} doc/developer/layout_internals.cpp layout_t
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
        @brief Type of the shape
      **/
      //================================================================================================================
      using shape_type  = Shape;

      //================================================================================================================
      /**
        @brief Type of the stride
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

      //================================================================================================================
      /**
        @brief Returns the layout itself

        A collection derives from its layout, so `c->layout()` calls this member and returns the
        layout of the collection `c`.
      **/
      //================================================================================================================
      // Returns the layout's own sub-object (never an enclosing object) : the cast runs here so it
      // can reach layout_t through the enclosing collection's *private* bases.
      template<typename Self>
      [[nodiscard]] KIWAKU_ABI constexpr decltype(auto) layout(this Self&& self) noexcept
      {
        using self_t = __::copy_cvref_t<Self, layout_t>;
        return kwk::__::forward_like<Self>(static_cast<self_t&>(self));
      }

      //================================================================================================================
      /**
        @brief Number of flat extents of the shape

        The member `ndim` of a shape counts a nested extent as one extent, so the shape
        \f$((2, 3), 4)\f$ has an `ndim` of 2, and its layout has an `ndim` of 3.
      **/
      //================================================================================================================
      static constexpr size_type                   ndim = flat_ndim;

      //================================================================================================================
      /**
        @brief Number of positions of the layout, the size of its shape
      **/
      //================================================================================================================
      [[nodiscard]] KIWAKU_ABI constexpr size_type size() const noexcept { return shape().size(); }

      //================================================================================================================
      /**
        @brief Cosize of the stride over the shape, `stride().cosize(shape())`

        If no step is negative, the cosize is the number of slots that the elements span, both ends
        included. A negative step can make these two numbers differ. In a 4-by-6 row-major layout,
        the layout of columns 5, 3, and 1 has the stride \f$(6, -2)\f$ and a cosize of 15, while
        its elements span 23 slots.

        @return the cosize, which is a `size_type`.
      **/
      //================================================================================================================
      // Span of the underlying storage : the interval [0, cosize).
      [[nodiscard]] KIWAKU_ABI constexpr size_type cosize() const noexcept
      {
        return stride().cosize(shape());
      }

      //================================================================================================================
      /**
        @brief Returns the first position and the layout of a slice

        The subscript takes one argument per top-level extent, at least one of which is not an
        index, and converts each with `kwk::to_slicer`. Its result is a `kumi::tuple` of two
        elements:
        - the first position of the slice, which `kwk::origin` computes.
        - the layout of the slice. `kwk::reshape` computes its shape, and `kwk::restride`
          computes its stride from the slicers returned by `kwk::__::stepped`.

        The layout of the slice has no offset. The
        [slicing subscript](@ref kwk_dev_collection_slice) of a collection computes the slot of
        the first position and builds a view there.

        @tparam S the slicer types.
        @param s the slicers, one per top-level extent.

        ## Example:
        @snippet{trimleft} doc/developer/layout_internals.cpp layout_slice
      **/
      //================================================================================================================
      template<typename Self, kwk::concepts::slicer... S>
        requires(!(... && is_index_v<S>))
      constexpr auto operator[](this Self&& self,
                                S&&... s) noexcept((... && is_nothrow_slicer_v<S>))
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
        @brief Returns the result of a tiler's solver called on this layout and a tile

        The tile is the layout of a default-constructed `TShape` and a default-constructed
        `TStride`. A collection has no subscript that takes a tiler.

        @param t the tiler.
        @return the layout that the solver of `t` returns.
      **/
      //================================================================================================================
      template<typename Self, typename T, typename TShape, typename TStride>
      constexpr auto operator[](this Self&& self, kwk::tiler<T, TShape, TStride> const& t) noexcept
      {
        return t.solver()(KIWAKU_FWD(self), __::layout_t {TShape {}, TStride {}});
      }

      //================================================================================================================
      /**
        @brief Splits a layout according to the number of integral subscript arguments

        Only the number of arguments determines the result, never their values:
        - with `ndim` arguments, the result is the layout itself.
        - with fewer arguments, the result is a `kumi::tuple` of two layouts. The shape and the
          stride are cut after as many top-level elements as there are arguments, or after the
          first element if the first extent is nested.
        - with more arguments, the result is `void`.

        A collection never calls the subscript. The view of a
        [partial index](@ref kwk_dev_collection_partial) takes its shape from
        `kwk::__::inner_shape` and its stride from `kwk::__::inner_stride`.

        @tparam Self the type of the layout.
        @tparam Idxs the index types, integral values.
        @param self the layout.

        ## Example:
        @snippet{trimleft} doc/developer/layout_internals.cpp layout_split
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
        @brief Direct sum of two layouts, a two-block layout

        The shape of the result has two [blocks](@ref kwk_dev_layout_algebra). The first is the
        shape of `lhs`, and the second is the shape of `rhs`. The stride of the result has the
        stride of `lhs` and the stride of `rhs` as its two blocks, in the same order, with their
        nesting and their steps unchanged. `merge(lhs, rhs)` and `lhs && rhs` return the same
        layout.

        @param lhs the first block.
        @param rhs the second block.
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
        @brief First block of a layout, the inverse of the direct sum

        The shape and the stride of the result are the first top-level elements of `lhs.shape()`
        and `lhs.stride()`. The operator does not read `rhs`, so `(A + B) - B` is `A` for every
        `B`.

        @param lhs the layout whose first block is returned.
        @param rhs any layout, whose value does not change the result.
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
        @brief Tensor product of two layouts

        The shape of the result has the shape of `lhs` as its first block and the shape of `rhs`
        as its second. Its stride also has two blocks. The first is the stride of `lhs`, with each
        step multiplied by the element count of `rhs` through `kwk::__::scale_stride`. The second
        is the stride of `rhs`. The product of two compact layouts is compact.

        @param lhs the outer factor.
        @param rhs the inner factor.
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
        @brief Division of a layout by the inner factor of a tensor product

        The shape of the result is the first block of `lhs.shape()`. Its stride is the first block
        of `lhs.stride()`, with each step divided by the element count of `rhs` through
        `kwk::__::unscale_stride`. The result depends only on the element count of `rhs`, and
        `(A * B) / B` is `A`.

        @param lhs the tensor product.
        @param rhs the inner factor.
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
        @brief Remainders of a layout's extents by another layout's extents

        The result has a flat shape. Each flat extent of `lhs` is replaced by its remainder, with
        the C++ operator `%`:
        - by the extent of `rhs`, if `rhs` has a single flat extent.
        - otherwise by the flat extent of `rhs` at the same place. A `static_assert` then fails
          unless both layouts have the same number of flat extents.

        The result has the flat stride of `lhs`.

        @param lhs the layout whose extents are divided.
        @param rhs the layout whose extents are the divisors.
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
        @brief Two-block layout, the same as the direct sum

        The shape of the result has the shape of `lhs` as its first block and the shape of `rhs`
        as its second. Its stride has the stride of `lhs` and the stride of `rhs` as its two
        blocks, in the same order, with their nesting and their steps unchanged.
        `operator&&` calls the function, and `operator+` returns the same layout.

        @param lhs the first block.
        @param rhs the second block.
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
        @brief Two-block layout, the result of `merge(lhs, rhs)`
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
        @brief Concatenation of the blocks of two layouts

        The result's shape has the top-level elements of `lhs.shape()` followed by the
        top-level elements of `rhs.shape()`, with no level of nesting around either. Its stride
        follows the same rule, and no step changes.

        @param lhs the layout whose blocks come first.
        @param rhs the layout whose blocks come last.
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
        @brief Layout with the flat extents and the flat steps of the layout

        The result has a flat shape and a flat stride, one extent and one step per flat axis. Unary
        `operator*` returns the same layout.
      **/
      //================================================================================================================
      constexpr auto coalesce() const noexcept
      {
        return __::layout_t {as_shape(kumi::flatten_all(shape())),
                             as_stride(kumi::flatten_all(stride()))};
      }

      //================================================================================================================
      /**
        @brief Layout with the flat extents and the flat steps, the result of `coalesce()`
      **/
      //================================================================================================================
      constexpr auto operator*() const noexcept { return coalesce(); }

      //================================================================================================================
      /**
        @brief Writes the shape, then `" : "`, then the stride of the layout
      **/
      //================================================================================================================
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
    @brief Tests whether a layout maps its positions to distinct slots from 0 to `size() - 1`

    `kwk::__::compact_mapping` runs the test on the flat extents and the flat steps. The result is
    exact for a layout with at least one position.

    | Shape | Stride | Result | Reason |
    |-------|--------|--------|--------|
    | \f$(2, 3)\f$ | \f$(3, 1)\f$ | true | row-major |
    | \f$(2, 3)\f$ | \f$(1, 2)\f$ | true | column-major |
    | \f$(2, 3)\f$ | \f$(1, 1)\f$ | false | 1 is the step of two axes |
    | \f$(2, 2, 3)\f$ | \f$(3, 2, 3)\f$ | false | 3 is the step of two axes, cosize and size 12 |
    | \f$(2, 3)\f$ | \f$(-1, 3)\f$ | false | the smallest step is -1, cosize and size 6 |
    | \f$(1, 3)\f$ | \f$(0, 1)\f$ | true | an axis of extent 1 is not tested |
    | \f$(2, (2, 3))\f$ | \f$(6, (3, 1))\f$ | true | the test runs on the flat extents and steps |

    @tparam Shape the shape type of the layout.
    @tparam Stride the stride type of the layout.
    @param t the layout.
    @return `true` if the layout is compact.

    ## Example:
    @snippet{trimleft} doc/developer/layout_internals.cpp compact_mapping
  **/
  //====================================================================================================================
  template<kwk::concepts::shape Shape, kwk::concepts::stride Stride>
  [[nodiscard]] constexpr bool is_compact(layout<Shape, Stride> const& t) noexcept
  {
    return __::compact_mapping(t.shape(), t.stride());
  }
}
