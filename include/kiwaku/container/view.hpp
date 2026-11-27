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

    Passes the user options in the correct order to the collection class to build the concrete
    object. Options are always passed in the same order, so two views with the same options in
    different orders are guaranteed to yield the same type.

    A view never owns memory : it borrows a source (C array, `std::array`, `std::vector`, pointer,
    or a range) and reads it through a deduced layout and accessor chain. The source is passed as
    `kwk::source = ...` and any additional settings (shape, boundaries, base index,
    interpolators, `kwk::callable` options, finders) as ordering-independent fields.

    A view over a *collection* is built with the collection as a **source**, passed as
    `kwk::source = my_collection`, and the view derives its whole traversal (kind, storage order,
    shape, addressing) from the collection's own components instead of re-stating them. An
    optional `kwk::offset = n` anchors the view at flat element `n` of the collection (a sub-view).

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
    @brief Computes the concrete type of a `kwk::view` over `Source` with the given `Opts`.

    @tparam Source the type of the data source.
    @tparam Opts the setting field types passed to `kwk::view`.
  **/
  //====================================================================================================================
  template<typename Source, kumi::concepts::field... Opts>
  using view_t = decltype(view(kwk::source = std::declval<Source>(), std::declval<Opts>()...));
}
