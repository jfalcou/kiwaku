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
#include <kiwaku/utility/numeric/fixed.hpp>
#include <kumi/kumi.hpp>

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
    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief The value of the option `kwk::base_index`, a base index known at compile time

      @tparam N the base index, which can be negative. The member `value` is of type
                `kwk::config::index_type`, and the class converts to that type.

      ## Example:
      @snippet{trimleft} doc/developer/options_internals.cpp base_index_option
    **/
    //==================================================================================================================
    template<kwk::config::index_type N> struct base_index_option
    {
      using element_type                             = kwk::config::index_type;
      static constexpr kwk::config::index_type value = N;

      constexpr operator kwk::config::index_type() const noexcept { return value; }
    };

    struct base_index_id : kumi::identifier<base_index_id>
    {
      template<auto N> constexpr auto operator=(kwk::constant<N> const&) const noexcept
      {
        static_assert(std::in_range<kwk::config::index_type>(kwk::constant<N>::value),
                      "[KIWAKU] - a base index is outside the range of kwk::config::index_type");
        constexpr auto origin = static_cast<kwk::config::index_type>(kwk::constant<N>::value);
        return kumi::field<base_index_id, base_index_option<origin>> {};
      }

      template<kwk::config::index_type N>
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
