//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/container/builder.hpp>

namespace kwk
{
  //====================================================================================================================
  /**
    @ingroup container
    @brief Function object that builds a view, a collection that borrows the elements of its
           source

    The call gives the builder its options. The storage of a view over memory is a pointer to the
    first byte of the source, and a source of `const` elements gives a view whose elements are
    read-only. A call with `kwk::allocator` gives the builder an owning bag, and returns a table.

    The options contain `kwk::source` or `kwk::callable`. The source is neither a
    `kwk::__::expiring_view` nor a temporary that owns its elements, such as a `std::vector` given
    by `std::move`. `kwk::table` accepts both as its source.

    ## Example:
    @include doc/container.cpp
  **/
  //====================================================================================================================
  struct view_type
  {
    template<kumi::concepts::field Source, kumi::concepts::field... Options>
      requires(__::viewable_v<Source, Options...>)
    KIWAKU_ABI constexpr auto operator()(Source&& s, Options&&... opts) const
    {
      return builder(kwk::options {KIWAKU_FWD(s), KIWAKU_FWD(opts)...});
    }
  } inline constexpr view;

  //====================================================================================================================
  /**
    @ingroup container
    @brief The type that `kwk::view` returns for a source of the type `Source` and options of
           the types `Opts`

    @tparam Source the type of the source.
    @tparam Opts the option types.
  **/
  //====================================================================================================================
  template<typename Source, kumi::concepts::field... Opts>
  using view_t = decltype(view(kwk::source = std::declval<Source>(), std::declval<Opts>()...));
}
