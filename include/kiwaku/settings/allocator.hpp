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

    This group includes components that define the allocator used by KIWAKU containers, allowing
    users to specify custom memory management strategies for their containers.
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

      friend constexpr auto to_str(allocator_id) { return kumi::str {"Allocator"}; }
    };

    template<typename T> struct allocator_option
    {
      using element_type    = T;
      using type            = allocator_option<T>;
      using identifier_type = allocator_id;
      using label_type      = kumi::str;

      T                           value;

      constexpr auto              operator()(identifier_type) const { return *this; }

      static constexpr label_type label() { return kumi::str {"Allocator"}; }

      template<typename CharT, typename Traits>
      friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                           allocator_option const&) noexcept
      {
        return os << "Allocator: " << kumi::_::typer<T>();
      }
    };
  }

  //====================================================================================================================
  /**
    @ingroup settings-allocator
    @brief Identifier for the allocator setting for containers

    Identifies the allocator setting for KIWAKU containers, which specifies the allocator used by
    the container.

    ## Example:
    @include doc/allocator.cpp
  **/
  //====================================================================================================================
  inline constexpr __::allocator_id allocator {};

  namespace __
  {
    // Whether the bag names a freshly-owned region : an explicit `kwk::allocator`, or the table
    // factory's deduced one (`kwk::__::deduce_allocator`) — the builder's table-versus-view
    // fact, read off the two allocator slots.
    template<typename Bag>
    inline constexpr bool owns_region_of =
        decltype(get<kwk::__::deduce_allocator>(std::declval<Bag const&>()))::has_value ||
        decltype(get<kwk::allocator>(std::declval<Bag const&>()))::has_value;
  } // namespace __
}
