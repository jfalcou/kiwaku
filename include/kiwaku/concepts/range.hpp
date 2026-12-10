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
#include <kiwaku/concepts/pointer.hpp>

namespace kwk::concepts
{
  //====================================================================================================================
  /**
    @ingroup concepts
    @brief Concept specifying a type that supports the standard range interface.

    Models `kumi::concepts::container` : exposes `begin()`/`end()`/`size()` and is iterable.
    Example types : `std::vector<float>`, `std::array<double, 4>`.
  **/
  //====================================================================================================================
  template<typename Range>
  concept range = kumi::concepts::container<Range>;

  //====================================================================================================================
  /**
    @ingroup concepts
    @brief Concept specifying a range backed by a contiguous block of data.

    A `range` whose `kwk::data(T)` yields a pointer to its first element : addressable in place
  without iteration.
  **/
  //====================================================================================================================
  template<typename Range>
  concept contiguous_range = range<Range> && requires(Range&& r) {
    { kwk::data(r) };
  };

  //====================================================================================================================
  /**
    @ingroup concepts
    @brief Concept specifying a range whose size is a compile-time constant.

    A `contiguous_range` whose size is known at compile time
    (`kumi::has_static_size_v`). Example type : `std::array<float,4>`.
  **/
  //====================================================================================================================
  template<typename T>
  concept has_static_size = contiguous_range<T> && kumi::has_static_size_v<std::remove_cvref_t<T>>;

  //====================================================================================================================
  /**
    @ingroup concepts
    @brief Concept specifying a contiguous range with a compile-time size.

    A `contiguous_range` with a compile-time extent. Example type : `std::array<float,4>`.
  **/
  //====================================================================================================================
  template<typename T>
  concept contiguous_static_range = kwk::concepts::range<T> && has_static_size<T>;
}
