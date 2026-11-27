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

    Unlike a `kwk::view`, a table owns the memory it stores into. When no explicit source is
    given the builder appends a deduced allocator to allocate a fresh owning region (an inline
    stack blob for fully-static geometry, a heap blob otherwise). It also supports construction
    from flat or nested braced initializer lists, and any ordering-independent settings
    (`kwk::shape`, `kwk::source`, kinds, boundaries, `kwk::callable`, finders, ...) — a
    `kwk::callable` yields a function-backed space that owns no memory, for which the
    `kwk::generator` factory is the canonical spelling.

    A table over a *collection* is built with the collection as a **source**, passed as
    `kwk::source = my_collection`, and fills its own freshly-owned region from the collection
    (a product table reads the source's own topology per leaf; a uniform table byte-copies the
    re-pointed region). An optional `kwk::offset = n` anchors the table at flat element `n`.

    ## Example:
    @include doc/container.cpp
  **/
  //====================================================================================================================
  struct table_type
  {
    template<kumi::concepts::field... Options>
      requires(__::valid_options<std::remove_cvref_t<Options>...>)
    KWK_ABI constexpr auto operator()(Options&&... opts) const
    {
      // Appending `deduce_allocator` makes the builder allocate a fresh owning region (an inline
      // stack blob for fully-static geometry, a heap blob otherwise) and copy the source's bytes
      // into it. The element type keeps the source's constness, so it is a raw byte copy.
      return builder(kwk::options {KWK_FWD(opts)..., kwk::__::deduce_allocator});
    }

    // A braced initializer list is built through a dedicated *source* (`make_il_source`) — no
    // `std::vector` is ever materialized. These entries are deduction shims : C++ only deduces the
    // element type of a braced list through a concrete `std::initializer_list<P>` parameter. The
    // source is capped at rank <= 2; deeper / jagged lists are rejected. Each entry forwards the
    // list (always an rvalue), so a `view` over an initializer list cannot be built.
    template<typename E, kumi::concepts::field... Options>
    KWK_ABI constexpr auto operator()(std::initializer_list<E> init, Options&&... opts) const
    {
      return (*this)(kwk::__::make_il_source(KWK_FWD(init)), KWK_FWD(opts)...);
    }

    template<typename E, kumi::concepts::field... Options>
    KWK_ABI constexpr auto operator()(std::initializer_list<std::initializer_list<E>> init,
                                      Options&&... opts) const
    {
      static_assert(!kwk::__::is_initializer_list_v<E>,
                    "[KWK] - initializer-list source is capped at 2 nesting levels (jagged / "
                    "arbitrary-depth ND is deferred)");
      return (*this)(kwk::__::make_il_source(KWK_FWD(init)), KWK_FWD(opts)...);
    }
  } inline constexpr table;

  //====================================================================================================================
  /**
    @ingroup container
    @brief Computes the concrete type of a `kwk::table` built with the given `Opts`.

    @tparam Opts the setting field types passed to `kwk::table`.
  **/
  //====================================================================================================================
  template<kumi::concepts::field... Opts> using table_t = decltype(table(std::declval<Opts>()...));
}
