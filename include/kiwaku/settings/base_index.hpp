//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kumi/kumi.hpp>

namespace kwk
{
  //====================================================================================================================
  /**
    @defgroup settings-base-index  Container Base Index
    @ingroup settings
    @brief Components related to the base index of the container
  **/
  //====================================================================================================================

  namespace __
  {
    // Value type carried by `base_index = <kumi::index<N>>` (also via `c_index`/`fortran_index`).
    // It *is* a `kumi::index_t<N>` (base `N` reads through the inherited static `value`) and also
    // masquerades as a proper `kwk` option via `element_type`, which the `maybe` monad used by
    // `get<base_index>(opts)` requires — a bare `kumi::index_t<N>` cannot sit in an option bag.
    template<std::size_t N> struct base_index_option : kumi::index_t<N>
    {
      using element_type = kumi::index_t<N>;
    };
  }

  struct base_index_id : kumi::identifier<base_index_id>
  {
    template<std::size_t N> constexpr auto operator=(kumi::index_t<N> const&) const noexcept
    {
      return kumi::field<base_index_id, kwk::__::base_index_option<N>> {};
    }

    friend constexpr auto to_str(base_index_id) { return kumi::str {"Base Index"}; }
  };

  //====================================================================================================================
  /**
    @ingroup settings-base-index
    @brief Identifier for the base index setting for KIWAKU containers

    Identifies the base index setting for KIWAKU containers, which specifies the base index to be
    used within the container.

    ## Example:
    @include doc/base_index.cpp
  **/
  //====================================================================================================================
  inline constexpr base_index_id base_index    = {};

  //====================================================================================================================
  /**
    @ingroup settings-base-index
    @brief Pre-defined settings for 0-based indexing
    @see base_index
  **/
  //====================================================================================================================
  inline constexpr auto          c_index       = (base_index = kumi::index<0>);

  //====================================================================================================================
  /**
    @ingroup settings-base-index
    @brief Pre-defined settings for 1-based indexing
    @see base_index
  **/
  //====================================================================================================================
  inline constexpr auto          fortran_index = (base_index = kumi::index<1>);
}
