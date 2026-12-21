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
#include <cstddef>
#include <ostream>

namespace kwk::__
{
  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Class of the mark that `kwk::table` appends to its bag to make the bag own a region

    The class is its own identifier and its own option, with the label `"Deduced Allocator"` and
    without a value. It models `kwk::concepts::allocator` through two functions that are declared
    and never defined, and no **KIWAKU** code requires that model. The builder never calls these
    functions: a bag with the mark and without `kwk::allocator` receives a storage over
    `kwk::stack_allocator` or `kwk::heap_allocator`.

    ## Example:
    @snippet{trimleft} doc/developer/options_internals.cpp default_allocator
  **/
  //====================================================================================================================
  struct default_allocator
  {
    using element_type    = void;
    using type            = default_allocator;
    using identifier_type = default_allocator;
    using label_type      = __::label_constant<kwk::str {"Deduced Allocator"}>;

    constexpr auto        operator()(identifier_type const&) const { return *this; }

    static constexpr auto label() { return label_type::value; }

    template<typename CharT, typename Traits>
    friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                         default_allocator const&) noexcept
    {
      return os << "Deduced Allocator";
    }
  };

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Option that makes a bag own its region, with an allocator that the builder selects

    `kwk::table(opts...)` gives the bag `kwk::options {opts..., deduce_allocator}` to the builder,
    and `owns_region_of` is true for a bag that contains `deduce_allocator`. Without
    `kwk::allocator` in the bag, the builder selects the
    [storage backend](@ref kwk_dev_storage_selection): a stack backend when the shape and the
    stride are static and the region has at most `kwk::config::stack_limit()` bytes, a heap backend
    otherwise.

    ## Example:
    @snippet{trimleft} doc/developer/options_internals.cpp deduce_allocator
  **/
  //====================================================================================================================
  inline constexpr default_allocator deduce_allocator {};

  // These free functions are what makes `default_allocator` pass the allocator concept.
  void* allocate(default_allocator const&, std::size_t, std::size_t) noexcept;

  void  deallocate(default_allocator const&, void*) noexcept;
}
