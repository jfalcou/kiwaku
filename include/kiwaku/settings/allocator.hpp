//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/concepts/allocator.hpp>
#include <kiwaku/memory/allocators/allocator.hpp>
#include <kiwaku/settings/options.hpp>

namespace kwk
{
  //====================================================================================================================
  /**
    @defgroup settings-allocator  Container Allocator
    @ingroup settings
    @brief Components that define the allocator used by KIWAKU containers
  **/
  //====================================================================================================================

  namespace __
  {
    template<typename T> struct allocator_option;

    struct allocator_id : kumi::identifier<allocator_id>
    {
      template<concepts::allocator T> constexpr auto operator=(T const& cnst) const noexcept
      {
        return allocator_option<T> {cnst};
      }

      template<typename T>
        requires(!concepts::allocator<T>)
      constexpr auto        operator=(T const&) const = delete;

      friend constexpr auto to_str(allocator_id) { return kwk::str {"Allocator"}; }
    };

    template<typename T> struct allocator_option
    {
      using element_type    = T;
      using type            = allocator_option<T>;
      using identifier_type = allocator_id;
      using label_type      = __::label_constant<kwk::str {"Allocator"}>;

      T                     value;

      constexpr auto        operator()(identifier_type) const { return *this; }

      static constexpr auto label() { return label_type::value; }

      template<typename CharT, typename Traits>
      friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                           allocator_option const&) noexcept
      {
        return os << "Allocator: " << kumi::typer<T>();
      }
    };
  }

  //====================================================================================================================
  /**
    @ingroup settings-allocator
    @brief Identifier for the allocator setting for containers

    ## Example:
    @include doc/allocator.cpp
  **/
  //====================================================================================================================
  inline constexpr __::allocator_id allocator {};

  namespace __
  {
    //! @ingroup kiwaku_developer_builder
    //! @brief Whether a bag owns its region: it contains `kwk::allocator` or the mark that
    //!        `kwk::table` appends
    template<typename Bag>
    inline constexpr bool owns_region_of =
        decltype(get<kwk::__::deduce_allocator>(std::declval<Bag const&>()))::has_value ||
        decltype(get<kwk::allocator>(std::declval<Bag const&>()))::has_value;
  } // namespace __
}
