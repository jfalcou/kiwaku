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

    A type `T` models `kwk::concepts::range` if it models `kumi::concepts::container`, i.e. it
    exposes `begin()`/`end()`/`size()` and is iterable.

    ## Example types:
    + std::vector<float>
    + std::array<double,4>
  **/
  //====================================================================================================================
  template<typename Range>
  concept range = kumi::concepts::container<Range>;

  //====================================================================================================================
  /**
    @ingroup concepts
    @brief Concept specifying a range backed by a contiguous block of data.

    A type `T` models `kwk::concepts::contiguous_range` if it models `kwk::concepts::range` and
    `kwk::data(T)` yields a pointer to its first element, so the whole range can be addressed in
    place without iteration.

    ## Example types:
    + std::vector<float>
    + std::span<double>
    + std::array<float,4>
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

    A type `T` models `kwk::concepts::has_static_size` if it models `kwk::contiguous_range` and its
    size is a compile-time constant (`kumi::has_static_size_v`).

    ## Example types:
    + std::array<float,4>
  **/
  //====================================================================================================================
  template<typename T>
  concept has_static_size = contiguous_range<T> && kumi::has_static_size_v<std::remove_cvref_t<T>>;

  //====================================================================================================================
  /**
    @ingroup concepts
    @brief Concept specifying a contiguous range with a compile-time size.

    A type `T` models `kwk::concepts::contiguous_static_range` if it models `kwk::concepts::range`
    and `kwk::concepts::has_static_size` — a contiguous block whose extent is known at compile
    time.

    ## Example types:
    + std::array<float,4>
  **/
  //====================================================================================================================
  template<typename T>
  concept contiguous_static_range = kwk::concepts::range<T> && has_static_size<T>;
}
