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
#include <kiwaku/utility/layout/detail/compare.hpp>
#include <kiwaku/utility/layout/storage_order.hpp>

namespace kwk
{
  namespace __
  {
    // The slot P of flat axis I in a permuted stride scan : the P with `Order.generator(P, N)
    // == I`, the storage-order descriptor's preimage (its true inverse). A consteval, so its
    // result serves as the template argument of the un-permute. Bounded by N : a descriptor
    // that is not a permutation of the flat axes yields the out-of-range slot N, which
    // kumi::reorder rejects with a static_assert. (A `static_assert(false)` fallback in this
    // body would be the natural spelling, but GCC 16's constant evaluator then fails to fold
    // the generator comparison, so the recursion is bounded by `P < N` and yields the
    // out-of-range sentinel instead.)
    template<std::size_t I, std::size_t P, std::size_t N, storage_order_descriptor Order>
    consteval std::size_t inv_slot()
    {
      if(Order.generator(static_cast<int>(P), static_cast<int>(N)) == static_cast<int>(I)) return P;
      else if constexpr(P < N) return inv_slot<I, P + 1, N, Order>();
      else return N;
    }
  }

  //====================================================================================================================
  /**
    @class stride_t
    @ingroup layout-utility
    @brief Stride of multi-dimensional container (Supports Arbitrary Layouts)

    A nested product of per-dimension steps, one per mode of the matching shape : the number of
    elements to advance along each axis to reach the next one. Like a `kwk::shape`, each step is
    either a compile-time constant or a dynamic (runtime) value, and the stride can be nested to
    mirror a nested shape. A stride is a property over itself : `stride()` exposes its
    own value.

    ## Example:
    @include doc/layout.cpp
  **/
  //====================================================================================================================
  template<concepts::deep_extent auto... D>
  struct stride_t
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
    [[nodiscard]] KWK_ABI constexpr decltype(auto) stride(this Self&& self) noexcept
    {
      using self_t = __::copy_cvref_t<Self, stride_t>;
      return std::forward_like<Self>(static_cast<self_t&>(self));
    }

    //================================================================================================================
    /**
      @brief Number of dimensions in this stride
    **/
    //================================================================================================================
    static constexpr size_type                                   ndim = sizeof...(D);

    //================================================================================================================
    /**
      @brief Cosize of the layout : the extent of the underlying flat storage

      `1 + sum_(i=0)^(i<N) (shape(i) - 1) * stride(i)` — the size of the global interval
      `[0, cosize)` the layout's elements span (>= `size()` for non-compact layouts).

      @param t the shape the cosize is computed over.
      @return the number of elements the laid-out elements span.
    **/
    //================================================================================================================
    template<kumi::concepts::product_type T> constexpr size_type cosize(T&& t) const noexcept
    {
      // The fold runs in the position domain (the unsigned 64-bit `position_type`), where the
      // terms and the partial sums cannot signed-overflow : the final narrowing to the 32-bit
      // `size_type` is the layout's documented wrap for a span past the size domain, and it is
      // the true span mod 2^32 whatever the intermediate magnitudes (the position domain is a
      // multiple of 2^32). An empty or unresolved axis (extent 0) contributes its true term,
      // `-stride`, unsigned-wrapped — the same 32-bit value the read paths resolve.
      auto const widen = [](auto v) { return static_cast<kwk::config::position_type>(v); };
      auto const span  = kumi::inner_product(
          kumi::map(widen, kumi::flatten_all(KWK_FWD(t))),
          kumi::map(widen, kumi::flatten_all(*this)),
          kwk::config::position_type {1},
          kumi::function::plus,
          [](kwk::config::position_type e, kwk::config::position_type s) { return (e - 1) * s; });
      return static_cast<size_type>(span);
    }

    using storage_type   = __::as_sequence_t<D...>;

    constexpr stride_t() = default;

    template<concepts::deep_extent... S>
      requires(sizeof...(S) == sizeof...(D) &&
               storage_type::template follow_mapping<kumi::tuple<S...>>())
    constexpr stride_t(S... s)
        : storage_type {s...}
    {
    }

    // Equality is over the FLAT leaves (the embedding's slot function) : a nested stride and a
    // flat one with the same step run are the same embedding, whatever the shape's grouping.
    template<auto... StrideDims>
    friend constexpr bool operator==(stride_t const& a, stride_t<StrideDims...> const& b) noexcept
    {
      return kwk::__::flat_products_equal(a, b);
    }

    constexpr storage_type const& self() const { return static_cast<storage_type const&>(*this); }

    constexpr storage_type&       self() { return static_cast<storage_type&>(*this); }

    template<std::size_t I> KWK_ABI friend constexpr decltype(auto) get(stride_t const& s)
    {
      if constexpr(I >= stride_t::ndim) return kwk::fixed<0>;
      else return get<I>(s.self());
    }

    template<std::size_t I> KWK_ABI friend constexpr decltype(auto) get(stride_t& s)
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

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Alias for the stride type (natural name of the property)
  **/
  //====================================================================================================================
  template<concepts::deep_extent auto... D> using stride = stride_t<D...>;

  template<concepts::deep_extent... S>
  stride_t(S...) -> stride_t<__::as_dimension_v<std::unwrap_ref_decay_t<S>>...>;

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Transforms an arbitrary product type into a stride.

    Maps each leaf of the product to a stride dimension, recursing into nested products so a
    nested extent tree maps to a nested stride.

    @param t the product type to transform.
    @return the `stride_t` mirroring the structure of `t`.
  **/
  //====================================================================================================================
  template<kumi::concepts::product_type T> constexpr auto as_stride(T&& t)
  {
    return kumi::apply(
        [](auto&&... elt)
        {
          auto v_or_t = []<typename V>(V&& v)
          {
            if constexpr(kumi::concepts::product_type<V>) return as_stride(KWK_FWD(v));
            else return KWK_FWD(v);
          };
          return stride_t {v_or_t(KWK_FWD(elt))...};
        },
        KWK_FWD(t));
  }

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Computes the canonical stride of a shape for a storage order.

    The exclusive product scan of the (flattened) extents, permuted by the order : row-major
    scans right-to-left (the last mode has stride 1), column-major left-to-right, and a custom
    `storage_order_descriptor` — an arbitrary permutation of the flat axes — permutes them
    before the scan and is reverted with its true inverse afterwards. A nested extent
    contributes its whole flat run, in its own order, and the result is re-nested onto the
    shape's structure.

    @param t the shape to compute the stride of.
    @return the canonical `stride_t` of `t` for the given order.
  **/
  //====================================================================================================================
  // The descriptor rides on the template parameters (defaulted from the option's type) rather
  // than on a local variable : the generate-lambdas below use `O.generator(...)` as a template
  // argument, and GCC 16 ICEs (tsubst_expr) when that call reaches a REFERENCE-CAPTURED local
  // descriptor instead of a template parameter. The option's RULE is deliberately not read here
  // : the stride is the spatial fact, independent of the record axis' splice position.
  template<kumi::concepts::product_type T, typename Opt, storage_order_descriptor O = Opt::desc>
  constexpr auto to_stride(T&& t, Opt const&) noexcept
  {
    if constexpr(kumi::concepts::empty_product_type<T>) return kwk::stride_t {};
    else if constexpr(O == kwk::row_major_order)
    {
      auto&& strd = as_stride(
          kumi::exclusive_scan_right(kumi::function::multiplies, kumi::flatten_all(t), fixed<1>));
      return kwk::__::layout_cast<T>(KWK_FWD(strd));
    }
    else if constexpr(O == kwk::column_major_order)
    {
      auto&& strd = as_stride(
          kumi::exclusive_scan_left(kumi::function::multiplies, kumi::flatten_all(t), fixed<1>));
      return kwk::__::layout_cast<T>(KWK_FWD(strd));
    }
    else
    {
      // The scan runs over the FLAT extents : scanning the top-level modes alone would collapse
      // a nested extent (its inner strides lost), so the flat list is permuted, scanned, and the
      // result re-nested onto the shape's structure — the row / column-major idiom.
      auto           flat = kumi::flatten_all(KWK_FWD(t));
      constexpr auto N    = kumi::size_v<decltype(flat)>;
      constexpr auto perm = kumi::generate<N>(
          [ & ](auto i) { return kumi::index<O.generator(static_cast<int>(i), N)>; });

      auto permuted = kumi::apply([ & ]<std::size_t... I>(kumi::index_t<I>...)
                                  { return kumi::reorder<I...>(KWK_FWD(flat)); },
                                  perm);

      auto tmp      = kumi::exclusive_scan_right(kumi::function::multiplies, permuted, fixed<1>);

      // The descriptor is an arbitrary permutation of the flat axes, so the un-permute uses its
      // TRUE inverse (the preimage) : applying the descriptor again would only invert it for
      // self-inverse (involution) orders.
      constexpr auto inv = kumi::generate<N>(
          [ & ](auto i) { return kumi::index<__::inv_slot<static_cast<int>(i), 0, N, O>()>; });

      auto unpermuted = kumi::apply(
          [ & ]<std::size_t... P>(kumi::index_t<P>...) { return kumi::reorder<P...>(tmp); }, inv);

      return kwk::__::layout_cast<T>(as_stride(unpermuted));
    }
  }

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Restricts a stride to a set of slicers, one per dimension.

    Each dimension's stride is multiplied by its slicer's step, so the result strides the
    sliced sub-view over the same underlying storage.

    @param strd the stride to restrict.
    @param sl the slicers (a tuple of slicers, or one slicer per dimension).
    @return the stride of the sliced sub-view.
  **/
  //====================================================================================================================
  template<kwk::concepts::stride Stride, concepts::slicer... S>
  constexpr auto restride(Stride&& strd, kumi::tuple<S...> const& sl) noexcept
    requires(kumi::size_v<Stride> == sizeof...(S))
  {
    return kumi::apply(
        [](auto&&... elts)
        { return kwk::stride_t {slice_stride(get<0>(KWK_FWD(elts)), get<1>(KWK_FWD(elts)))...}; },
        kumi::zip(strd, sl));
  }

  template<kwk::concepts::stride Stride, concepts::slicer... S>
  constexpr auto restride(Stride&& strd, S const&... sl) noexcept
    requires(kumi::size_v<Stride> == sizeof...(S))
  {
    return restride(strd, kumi::make_tuple(to_slicer(sl)...));
  }
}

//======================================================================================================================
// Structured Binding Support
//======================================================================================================================
#if !defined(KWK_DOXYGEN_INVOKED)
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
  using to = kwk::stride<kwk::__::as_dimension_v<std::unwrap_ref_decay_t<Us>>...>;

  template<typename... Args> [[nodiscard]] KUMI_ABI static constexpr auto make(Args&&... args)
  {
    return kwk::stride_t {KUMI_FWD(args)...};
  }

  template<typename... Args> [[nodiscard]] KUMI_ABI static constexpr auto build(Args&&... args)
  {
    return kwk::stride_t {KUMI_FWD(args)...};
  }
};

#endif
