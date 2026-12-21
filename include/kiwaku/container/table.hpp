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
    @brief Function object that builds a table, a collection that owns its elements

    The call passes its options and the tag `kwk::__::deduce_allocator` to the builder. The table
    constructs its elements in a new region, from the source when the options name one, and the
    builder selects the [backend of that region](@ref kwk_dev_storage_selection).

    Two overloads take a `std::initializer_list` before the options, and give it to the first
    overload as the source. A list is flat or nested once, and a list nested twice fails a
    `static_assert`.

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
    @brief The type that `kwk::table` returns for options of types `Opts`

    @tparam Opts the option types.
  **/
  //====================================================================================================================
  template<kumi::concepts::field... Opts> using table_t = decltype(table(std::declval<Opts>()...));
}
