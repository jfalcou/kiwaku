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

    Four overloads take a nested `std::initializer_list` of up to four levels before the options,
    and pass the list to the builder as the source. The table element at position \f$(i, j)\f$ is
    the list element written as `[i][j]`, whatever the storage order. In a list of records, the
    outer level indexes the fields.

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

    template<typename E, kumi::concepts::field... Options>
    KIWAKU_ABI constexpr auto operator()(std::initializer_list<E> init, Options&&... opts) const
    {
      return from_list(KIWAKU_FWD(init), KIWAKU_FWD(opts)...);
    }

    template<typename E, kumi::concepts::field... Options>
    KIWAKU_ABI constexpr auto operator()(std::initializer_list<std::initializer_list<E>> init,
                                         Options&&... opts) const
    {
      return from_list(KIWAKU_FWD(init), KIWAKU_FWD(opts)...);
    }

    template<typename E, kumi::concepts::field... Options>
    KIWAKU_ABI constexpr auto
    operator()(std::initializer_list<std::initializer_list<std::initializer_list<E>>> init,
               Options&&... opts) const
    {
      return from_list(KIWAKU_FWD(init), KIWAKU_FWD(opts)...);
    }

    template<typename E, kumi::concepts::field... Options>
    KIWAKU_ABI constexpr auto
    operator()(std::initializer_list<
                   std::initializer_list<std::initializer_list<std::initializer_list<E>>>> init,
               Options&&... opts) const
    {
      return from_list(KIWAKU_FWD(init), KIWAKU_FWD(opts)...);
    }

  private:
    template<typename E, typename... Options>
    KIWAKU_ABI constexpr auto from_list(std::initializer_list<E>&& init, Options&&... opts) const
    {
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
