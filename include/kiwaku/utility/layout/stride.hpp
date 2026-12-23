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
#include <kiwaku/utility/layout/detail/compare.hpp>
#include <kiwaku/utility/layout/storage_order.hpp>

#include <kumi/kumi.hpp>

namespace kwk
{
  namespace __
  {
    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_layout
      @brief Finds the rank in memory that an axis mapping gives to a flat axis

      `slot_of` returns the rank of an axis, and is the inverse of an
      [axis mapping](@ref kwk_dev_layout_order), which returns the axis of a
      [rank in memory](@ref kwk_dev_layout_order). For a mapping other than the row-major and the
      column-major mappings, `kwk::to_stride` computes the steps in rank order, then calls
      `slot_of` to give each axis the step of its rank.

      @tparam I the index of the flat axis.
      @tparam N the number of flat axes.
      @tparam Order the axis mapping, called as `Order {}(p, N)` with a rank `p`.
      @return the first rank `p` for which the mapping returns `I`, or `N` when no rank does.

      ## Example:
      @snippet{trimleft} doc/developer/layout_internals.cpp slot_of
    **/
    //==================================================================================================================
    template<std::size_t I, std::size_t N, typename Order> consteval std::size_t slot_of()
    {
      for(std::size_t p = 0; p < N; ++p)
        if(Order {}(static_cast<int>(p), static_cast<int>(N)) == static_cast<int>(I)) return p;
      return N;
    }

    //====================================================================================================================
    /**
      @class stride_t
      @ingroup layout-utility
      @brief Stride of a multi-dimensional container

      A stride gives each axis of a shape a step. Its template arguments, its storage, and its
      deduction guide are the same as for `kwk::__::shape_t`:
        - a static step is a `kwk::constant`.
        - a run-time step is stored as a `kwk::config::size_type`.
        - an entry can be a nested stride.

      A stride declares `ndim`, but neither `flat_ndim` nor `size()`. `get<I>` returns
      `kwk::fixed<0>` when `I` is at least `ndim`.

      A stride has a default constructor and a constructor from one argument per entry, and both
      behave like the matching shape constructors. No constructor checks the sign of a step:
      `kwk::stride {-1_c, 3_c}` is valid.

      ## Example:
      @include doc/layout.cpp
    **/
    //====================================================================================================================
    template<concepts::deep_extent auto... D>
    struct KIWAKU_STRUCT_ABI stride_t
        : __::self_property<stride_t<D...>, __::stride_id>
        , __::as_sequence_t<D...>
    {
      using size_type = kwk::config::size_type;

      //================================================================================================================
      /**
        @brief Exposes the stride as its own property.

        The cast runs here (a member of stride_t) so it can reach stride_t through the enclosing
        collection/layout's *private* bases.

        @tparam Self the stride's own type (value, lvalue or rvalue reference).
        @param self the stride to expose.
        @return the stride itself, forwarded with the value category of `self`.
      **/
      //================================================================================================================
      template<typename Self>
      [[nodiscard]] KIWAKU_ABI constexpr decltype(auto) stride(this Self&& self) noexcept
      {
        using self_t = __::copy_cvref_t<Self, stride_t>;
        return kwk::__::forward_like<Self>(static_cast<self_t&>(self));
      }

      //================================================================================================================
      /**
        @brief Number of dimensions in this stride
      **/
      //================================================================================================================
      static constexpr size_type                                   ndim = sizeof...(D);

      //================================================================================================================
      /**
        @brief Number of slots that a shape spans under the stride

        Each flat axis of `t` contributes the term \f$(\mathrm{extent} - 1) \cdot \mathrm{step}\f$.
        The result is 1 plus the sum of these terms, or 0 if an extent is 0. When no step is
        negative, every element lies between slot 0 and slot `cosize - 1`. The cosize exceeds the
        element count if the layout has gaps, and falls below it if several elements share a slot.

        Each term is computed in `kwk::config::position_type`, and the sum is converted to
        `size_type`. Under the default configuration, the unsigned sum is the signed sum modulo
        \f$2^{64}\f$. A negative step therefore gives a converted sum equal to the signed sum
        whenever the signed sum fits in `size_type`.

        @param t the shape the cosize is computed over.
        @return the element count spanned by the layout.
      **/
      //================================================================================================================
      template<kumi::concepts::product_type T> constexpr size_type cosize(T&& t) const noexcept
      {
        // Folded in the unsigned position domain : the terms cannot signed-overflow, and the narrow
        // to `size_type` is the documented wrap (true span modulo its range).
        auto const extents = kumi::flatten_all(KIWAKU_FWD(t));
        if(kumi::any_of(extents, [](auto e) { return static_cast<size_type>(e) == 0; }))
          return size_type {0};
        return static_cast<size_type>(kumi::inner_product(extents,
                                                          kumi::flatten_all(*this),
                                                          kwk::config::position_type {1},
                                                          kumi::function::plus,
                                                          [](auto e, auto s)
                                                          {
                                                            using P = kwk::config::position_type;
                                                            return (static_cast<P>(e) - 1) *
                                                                   static_cast<P>(s);
                                                          }));
      }

      using storage_type = __::as_sequence_t<D...>;

      //================================================================================================================
      /**
        @brief Default constructor, which sets every run-time step to 0
      **/
      //================================================================================================================
      constexpr stride_t()
          : storage_type()
      {
      }

      template<concepts::deep_extent... S>
        requires(sizeof...(S) == ndim && storage_type::template follow_mapping<kumi::tuple<S...>>())
      constexpr stride_t(S... s)
          : storage_type {s...}
      {
      }

      // Equality over the flat leaves (the embedding's slot function) : a nested and a flat stride
      // with the same step run are the same embedding.
      //================================================================================================================
      /**
        @brief Compares the flat steps of two strides

        The result is `false` when the two strides have different numbers of flat steps. The
        nesting is not compared, so `kwk::stride {12_c, kwk::stride {4_c, 1_c}}` equals
        `kwk::stride {12, 4, 1}`: a nested and a flat stride with equal steps map identical
        coordinates to identical slots.
      **/
      //================================================================================================================
      template<auto... StrideDims>
      friend constexpr bool operator==(stride_t const& a, stride_t<StrideDims...> const& b) noexcept
      {
        return kwk::__::flat_products_equal(a, b);
      }

      constexpr storage_type const& self() const { return static_cast<storage_type const&>(*this); }

      constexpr storage_type&       self() { return static_cast<storage_type&>(*this); }

      template<std::size_t I> KIWAKU_ABI friend constexpr decltype(auto) get(stride_t const& s)
      {
        if constexpr(I >= stride_t::ndim) return kwk::fixed<0>;
        else return get<I>(s.self());
      }

      template<std::size_t I> KIWAKU_ABI friend constexpr decltype(auto) get(stride_t& s)
      {
        if constexpr(I >= stride_t::ndim) return kwk::fixed<0>;
        else return get<I>(s.self());
      }

      template<typename CharT, typename Traits>
      friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                           stride_t const& s) noexcept
      {
        os << "(";
        kumi::for_each([ & ](auto e) { os << " " << e; }, s);
        return os << " )";
      }
    };
#if defined(SPY_COMPILER_IS_GCC) || defined(SPY_COMPILER_IS_MINGW32) ||                            \
    defined(SPY_COMPILER_IS_MINGW64)
    template<concepts::deep_extent... S>
    stride_t(S...) -> stride_t<as_dimension_v<std::unwrap_ref_decay_t<S>>...>;
#else
    template<concepts::deep_extent S0, concepts::deep_extent... S>
    stride_t(S0, S...) -> stride_t<as_dimension_v<std::unwrap_ref_decay_t<S0>>,
                                   as_dimension_v<std::unwrap_ref_decay_t<S>>...>;
#endif
  } // namespace __

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Alias for the stride type (natural name of the property)
  **/
  //====================================================================================================================
  template<concepts::deep_extent auto... D> using stride = __::stride_t<D...>;

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Transforms an arbitrary product type into a stride.

    The function applies the stride deduction guide to the elements of `t`, so each element
    becomes an entry and each nested product type a nested stride. The expression
    `kwk::of_stride = t` calls the function, so `t` can be any KUMI product type of steps.

    @param t the product type to transform.
    @return the `stride` mirroring the structure of `t`.
  **/
  //====================================================================================================================
  template<kumi::concepts::product_type T> constexpr auto as_stride(T&& t)
  {
    return kumi::apply(
        [](auto&&... elt)
        {
          [[maybe_unused]] auto v_or_t = []<typename V>(V&& v)
          {
            if constexpr(kumi::concepts::product_type<V>) return as_stride(KIWAKU_FWD(v));
            else return KIWAKU_FWD(v);
          };
          return __::stride_t {v_or_t(KIWAKU_FWD(elt))...};
        },
        KIWAKU_FWD(t));
  }

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Computes the stride that gives consecutive slots to the elements of a shape for a
           storage order

    The member `desc` of the storage order is its [axis mapping](@ref kwk_dev_layout_order), and
    the function uses the type of `desc` alone. The axes that vary faster in memory than an axis
    are the axes of higher [rank in memory](@ref kwk_dev_layout_order). An axis's step is the
    product of the flat extents along these axes:
    - with `kwk::__::row_major_mapping`, the product of the extents after the axis.
    - with `kwk::__::column_major_mapping`, the product of the extents before the axis.
    - with another permutation, the product of the extents along the axes ranked after the axis.
      The extents are put in rank order by the mapping, and `kwk::__::slot_of` gives each axis the
      step of its rank. A mapping that is not a permutation fails a `static_assert` of
      `kumi::reorder`.

    The products follow the arithmetic of `kwk::constant`: a step is static if it multiplies
    static extents alone, and the fastest axis gets the static step 1. `kwk::__::layout_cast` then
    nests the steps as the shape is nested.

    @param t the shape to compute the stride of.
    @return the stride of `t` for the storage order.
  **/
  //====================================================================================================================
  // The descriptor rides on the template parameters, not a local : the generate-lambdas use
  // `O.generator(...)` as a template argument (GCC 16 ICEs on a reference-captured descriptor).
  template<kumi::concepts::product_type T,
           typename Opt,
           typename O = std::remove_cv_t<decltype(Opt::desc)>>
  constexpr auto to_stride(T&& t, Opt const&) noexcept
  {
    if constexpr(std::is_same_v<O, __::row_major_mapping>)
    {
      auto&& strd = as_stride(
          kumi::exclusive_scan_right(kumi::function::multiplies, kumi::flatten_all(t), fixed<1>));
      return kwk::__::layout_cast<T>(KIWAKU_FWD(strd));
    }
    else if constexpr(std::is_same_v<O, __::column_major_mapping>)
    {
      auto&& strd = as_stride(
          kumi::exclusive_scan_left(kumi::function::multiplies, kumi::flatten_all(t), fixed<1>));
      return kwk::__::layout_cast<T>(KIWAKU_FWD(strd));
    }
    else
    {
      // Scan the flat extents : a top-level-only scan would collapse a nested extent (its inner
      // strides lost).
      auto           flat = kumi::flatten_all(KIWAKU_FWD(t));
      constexpr auto N    = kumi::size_v<decltype(flat)>;
      constexpr auto perm =
          kumi::generate<N>([ & ](auto i) { return kumi::index<O {}(static_cast<int>(i), N)>; });

      auto permuted = kumi::apply([ & ]<std::size_t... I>(kumi::index_t<I>...)
                                  { return kumi::reorder<I...>(KIWAKU_FWD(flat)); },
                                  perm);

      auto tmp      = kumi::exclusive_scan_right(kumi::function::multiplies, permuted, fixed<1>);

      // The un-permute uses the true inverse (the preimage) : re-applying the descriptor only
      // inverts self-inverse (involution) orders.
      constexpr auto inv = kumi::generate<N>(
          [ & ](auto i) { return kumi::index<__::slot_of<static_cast<int>(i), N, O>()>; });

      auto unpermuted = kumi::apply(
          [ & ]<std::size_t... P>(kumi::index_t<P>...) { return kumi::reorder<P...>(tmp); }, inv);

      return kwk::__::layout_cast<T>(as_stride(unpermuted));
    }
  }

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Computes the stride of a slice from a stride and its slicers

    Each step of the result is `kwk::slice_stride` of a step of `strd` and of its slicer. The
    slicers come as a single `kumi::tuple`, or as arguments that the second overload converts with
    `kwk::to_slicer`. For the stride of a [slice](@ref kwk_dev_layout_slice), the subscript of a
    layout calls the function with the results of `kwk::__::stepped`.

    @param strd the stride to restrict.
    @param sl the slicers (a tuple of slicers, or one slicer per dimension).
    @return the stride of the sliced sub-view.
  **/
  //====================================================================================================================
  template<kwk::concepts::stride Stride, concepts::slicer... S>
  constexpr auto restride(Stride&& strd, kumi::tuple<S...> const& sl) noexcept
    requires(kumi::size_v<Stride> == sizeof...(S))
  {
    return as_stride(kumi::map([ & ](auto&& m, auto&& s) { return slice_stride(KIWAKU_FWD(m), s); },
                               KIWAKU_FWD(strd),
                               sl));
  }

  template<kwk::concepts::stride Stride, concepts::slicer... S>
  constexpr auto restride(Stride&& strd,
                          S const&... sl) noexcept((... && __::is_nothrow_slicer_v<S>))
    requires(kumi::size_v<Stride> == sizeof...(S))
  {
    return restride(strd, kumi::make_tuple(kwk::to_slicer(sl)...));
  }
}

//======================================================================================================================
// Structured Binding Support
//======================================================================================================================
#if !defined(KIWAKU_DOXYGEN_INVOKED)
template<auto... StrideDims>
struct std::tuple_size<kwk::stride<StrideDims...>>
    : std::integral_constant<std::size_t, sizeof...(StrideDims)>
{
};

template<std::size_t I, auto... StrideDims> struct std::tuple_element<I, kwk::stride<StrideDims...>>
{
  using type = std::remove_cvref_t<decltype(get<I>(std::declval<kwk::stride<StrideDims...>>()))>;
};

template<auto... D> struct kumi::builder<kwk::stride<D...>>
{
  using type = kwk::stride<D...>;

  template<typename... Us>
  using to = kwk::stride<kwk::as_dimension_v<std::unwrap_ref_decay_t<Us>>...>;

  template<typename... Args>
    requires requires { kwk::__::stride_t {std::declval<Args>()...}; }
  [[nodiscard]] KUMI_ABI static constexpr auto make(Args&&... args)
  {
    return kwk::__::stride_t {KUMI_FWD(args)...};
  }

  template<typename... Args> [[nodiscard]] KUMI_ABI static constexpr auto build(Args&&... args)
  {
    return kwk::__::stride_t {KUMI_FWD(args)...};
  }
};

#endif
