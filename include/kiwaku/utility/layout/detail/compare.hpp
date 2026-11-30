//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

namespace kwk
{
  namespace __
  {
    // Element-wise equality of two kumi product types (shapes / strides / nested groups), compared
    // through their own ADL `get<I>` protocol — NOT `kumi::to_tuple`, which would drop product-type
    // semantics. A `get<I>` fold naturally handles mixed static/dynamic/nested composition and
    // reports `false` as soon as ranks differ.
    template<typename X, typename Y, std::size_t... I>
    constexpr bool products_equal_impl(X const& x, Y const& y, std::index_sequence<I...>) noexcept
    {
      return ((get<I>(x) == get<I>(y)) && ...);
    }

    template<typename X, typename Y> constexpr bool products_equal(X const& x, Y const& y) noexcept
    {
      if constexpr(X::ndim != Y::ndim) return false;
      else return products_equal_impl(x, y, std::make_index_sequence<X::ndim> {});
    }

    // Element-wise equality of two products over their FLAT leaves : the slot-function fact of
    // an embedding, where the grouping of the axes is invisible — a nested {a, {b, c}} and a
    // flat {a, b, c} address the very same flat slots, so they compare equal.
    template<typename X, typename Y>
    constexpr bool flat_products_equal(X const& x, Y const& y) noexcept
    {
      if constexpr(kumi::size_v<kumi::result::flatten_all_t<X>> !=
                   kumi::size_v<kumi::result::flatten_all_t<Y>>)
        return false;
      else
        return products_equal_impl(
            kumi::flatten_all(x),
            kumi::flatten_all(y),
            std::make_index_sequence<kumi::size_v<kumi::result::flatten_all_t<X>>> {});
    }
  }
}
