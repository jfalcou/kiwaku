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
    // A `kumi::index_t<N>` with `element_type` so it can sit in the option bag.
    template<std::size_t N> struct base_index_option : kumi::index_t<N>
    {
      using element_type = kumi::index_t<N>;
    };

    struct base_index_id : kumi::identifier<base_index_id>
    {
      template<std::size_t N> constexpr auto operator=(kumi::index_t<N> const&) const noexcept
      {
        return kumi::field<base_index_id, base_index_option<N>> {};
      }

      friend constexpr auto to_str(base_index_id) { return kwk::str {"Base Index"}; }
    };
  }

  //====================================================================================================================
  /**
    @ingroup settings-base-index
    @brief Identifier for the base index setting for KIWAKU containers

    ## Example:
    @include doc/base_index.cpp
  **/
  //====================================================================================================================
  inline constexpr __::base_index_id base_index    = {};

  //====================================================================================================================
  /**
    @ingroup settings-base-index
    @brief Pre-defined settings for 0-based indexing
    @see base_index
  **/
  //====================================================================================================================
  inline constexpr auto              c_index       = (base_index = kumi::index<0>);

  //====================================================================================================================
  /**
    @ingroup settings-base-index
    @brief Pre-defined settings for 1-based indexing
    @see base_index
  **/
  //====================================================================================================================
  inline constexpr auto              fortran_index = (base_index = kumi::index<1>);
}
