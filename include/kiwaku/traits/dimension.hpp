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
    // Storage form per extent : product verbatim, wildcard → `size_type`, other constant. Declared,
    // never defined (`decltype` only).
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

    The type a shape/stride stores for one extent : `size_type` for a wildcard, a compile-time
    `constant` otherwise.
  **/
  //====================================================================================================================
  template<auto N> using as_normalized_dimension_t = decltype(__::normalize_dimension<N>);

  //====================================================================================================================
  /**
    @ingroup traits
    @brief The value-level dimension rule

    The value a shape/stride stores for one extent : static keeps its compile-time value, dynamic
    (or wildcard) becomes `kwk::_`, a nested extent keeps itself.
  **/
  //====================================================================================================================
  template<typename T> extern T as_dimension_v;

  template<kwk::concepts::static_extent T>
  inline constexpr typename T::value_type as_dimension_v<T> = T::value;

  template<kwk::concepts::dynamic_extent T>
  inline constexpr kwk::wildcard_t                            as_dimension_v<T> = kwk::_;

  template<kumi::concepts::product_type T> inline constexpr T as_dimension_v<T> = T {};

  namespace __
  {
    // The `compressed_tuple` of the normalized forms of a pack of extents : a shape/stride's
    // storage type (static ones EBO away).
    template<kwk::concepts::deep_extent auto... Extents>
    using as_sequence_t =
        decltype(kwk::__::compressed_tuple(std::declval<as_normalized_dimension_t<Extents>>()...));
  } // namespace __
}
