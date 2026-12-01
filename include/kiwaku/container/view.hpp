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

    ## Example:
    @include doc/container.cpp
  **/
  //====================================================================================================================
  struct view_type
  {
    template<kumi::concepts::field Source, kumi::concepts::field... Options>
      requires(__::valid_options<std::remove_cvref_t<Source>, std::remove_cvref_t<Options>...>)
    KWK_ABI constexpr auto operator()(Source&& s, Options&&... opts) const
    {
      return builder(kwk::options {KWK_FWD(s), KWK_FWD(opts)...});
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
