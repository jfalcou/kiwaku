//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/utility/numeric/fixed.hpp>
#include <kumi/kumi.hpp>

#include <cstddef>
#include <utility>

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
      template<auto N> constexpr auto operator=(kwk::constant<N> const&) const noexcept
      {
        static_assert(std::cmp_greater_equal(kwk::constant<N>::value, 0),
                      "[KIWAKU] - a base index is negative");
        constexpr auto origin = static_cast<std::size_t>(kwk::constant<N>::value);
        return kumi::field<base_index_id, base_index_option<origin>> {};
      }

      template<std::size_t N>
      constexpr auto
      operator=(kumi::field<base_index_id, base_index_option<N>> const& option) const noexcept
      {
        return option;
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
  inline constexpr auto              c_index       = (base_index = fixed<0>);

  //====================================================================================================================
  /**
    @ingroup settings-base-index
    @brief Pre-defined settings for 1-based indexing
    @see base_index
  **/
  //====================================================================================================================
  inline constexpr auto              fortran_index = (base_index = fixed<1>);
}
