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
    @brief View factory : builds a borrowed (non-owning, zero-copy) collection.

    `kwk::source` borrows a C array, vector, pointer, or range via a deduced layout/accessor chain.
    A temporary owning range or collection as `kwk::source` does not compile. A call without a
    `kwk::source` or a `kwk::callable` does not compile either.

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
    @brief Concrete type of a `kwk::view` over `Source` with the given `Opts`.

    @tparam Source the type of the data source.
    @tparam Opts the setting field types passed to `kwk::view`.
  **/
  //====================================================================================================================
  template<typename Source, kumi::concepts::field... Opts>
  using view_t = decltype(view(kwk::source = std::declval<Source>(), std::declval<Opts>()...));
}
