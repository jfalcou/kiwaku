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

#include <initializer_list>

namespace kwk
{
  //====================================================================================================================
  /**
    @ingroup container
    @brief Table factory : builds an *owning* collection.

    Without an explicit `kwk::source`, the builder appends an inline stack or heap allocator.

    ## Example:
    @include doc/container.cpp
  **/
  //====================================================================================================================
  struct table_type
  {
    template<kumi::concepts::field... Options>
    KIWAKU_ABI constexpr auto operator()(Options&&... opts) const
    {
      // `deduce_allocator` makes the builder allocate a new owning region and copy the
      // source's bytes into it; the element type keeps the source's constness (raw byte copy).
      return builder(kwk::options {KIWAKU_FWD(opts)..., kwk::__::deduce_allocator});
    }

    // A braced initializer list rides a dedicated source (`make_il_source`) — no `std::vector`
    // is materialized, and the rvalue-only path keeps a `view` over a list unbuildable. The base
    // bag is not a kumi field, so it rides the `source` slot wrapped in the `source_id` field —
    // the same wrapping the `kwk::source = ...` protocol produces.
    template<typename E, kumi::concepts::field... Options>
    KIWAKU_ABI constexpr auto operator()(std::initializer_list<E> init, Options&&... opts) const
    {
      using bag_t = std::remove_cvref_t<decltype(kwk::__::make_il_source(KIWAKU_FWD(init)))>;
      return (*this)(
          kumi::field<kwk::__::source_id, bag_t> {kwk::__::make_il_source(KIWAKU_FWD(init))},
          KIWAKU_FWD(opts)...);
    }

    template<typename E, kumi::concepts::field... Options>
    KIWAKU_ABI constexpr auto operator()(std::initializer_list<std::initializer_list<E>> init,
                                         Options&&... opts) const
    {
      static_assert(!kwk::__::is_initializer_list_v<E>,
                    "[KIWAKU] - initializer-list source is capped at 2 nesting levels (jagged / "
                    "arbitrary-depth ND is deferred)");
      using bag_t = std::remove_cvref_t<decltype(kwk::__::make_il_source(KIWAKU_FWD(init)))>;
      return (*this)(
          kumi::field<kwk::__::source_id, bag_t> {kwk::__::make_il_source(KIWAKU_FWD(init))},
          KIWAKU_FWD(opts)...);
    }
  } inline constexpr table;

  //====================================================================================================================
  /**
    @ingroup container
    @brief Concrete type of a `kwk::table` built with the given `Opts`.

    @tparam Opts the setting field types passed to `kwk::table`.
  **/
  //====================================================================================================================
  template<kumi::concepts::field... Opts> using table_t = decltype(table(std::declval<Opts>()...));
}
