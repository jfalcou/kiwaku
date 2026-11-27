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
#include <kiwaku/concepts/extent.hpp>
#include <kiwaku/traits/wildcard.hpp>
#include <kiwaku/utility/numeric/fixed.hpp>
#include <kiwaku/utility/numeric/wildcard.hpp>

#include <cstddef>
#include <utility>

namespace kwk
{
  namespace __
  {
    // The normalized STORAGE form of one dimension, selected by partial specialization on the
    // value : a (possibly nested) product type is kept verbatim, a wildcard extent becomes the
    // runtime `size_type`, and any other (compile-time) value is absorbed into a `constant`
    // (EBOs to zero bytes). The specializations are declared but never defined : only the TYPE
    // of the matching one is read (via `decltype`), so no dimension type is ever instantiated.
    template<auto N> extern constant<N>                              normalize_dimension;

    template<kumi::concepts::product_type auto N> extern decltype(N) normalize_dimension<N>;

    template<auto N>
      requires(kwk::is_wildcard_v<decltype(N)>)
    extern kwk::config::size_type normalize_dimension<N>;
  }

  //====================================================================================================================
  /**
    @ingroup traits
    @brief Normalized storage form of a single dimension

    `kwk::as_normalized_dimension_t<N>` is the type a shape/stride stores for one extent : the
    runtime `size_type` for a wildcard extent, the product type itself for a nested extent, and
    a compile-time `constant` for anything else. It reads the declared type of the matching
    `__::normalize_dimension` specialization without instantiating it.
  **/
  //====================================================================================================================
  template<auto N> using as_normalized_dimension_t = decltype(__::normalize_dimension<N>);

  namespace __
  {
    // The value-level twin of `normalize_dimension` : the value a shape/stride carries as its
    // extent NTTP. A shape is parameterized by types, so its NTTPs hold the VALUES this yields :
    // the absorbed compile-time value (its `value_type`) for a static extent, the wildcard for a
    // dynamic one, the product itself for a nested extent. The primary is never defined : a type
    // matching no specialization is not a valid dimension. The specializations are disjoint :
    // the wildcard is a dynamic extent marker, excluded from `static_extent` in
    // `concepts/extent.hpp`.
    template<typename T> extern T as_dimension_v;

    template<kwk::concepts::static_extent T>
    inline constexpr typename T::value_type as_dimension_v<T> = T::value;

    template<kwk::concepts::dynamic_extent T>
    inline constexpr kwk::wildcard_t                            as_dimension_v<T> = kwk::_;

    template<kumi::concepts::product_type T> inline constexpr T as_dimension_v<T> = T {};

    // The `compressed_tuple` of the normalized forms of a pack of extents : the storage type of
    // a `shape` / `stride` (one normalized dimension per extent, static ones EBO away).
    template<kwk::concepts::deep_extent auto... Extents>
    using as_sequence_t =
        decltype(kwk::__::compressed_tuple(std::declval<as_normalized_dimension_t<Extents>>()...));
  }
}
