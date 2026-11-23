//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/detail/detail.hpp>
#include <kiwaku/traits/stage_traits.hpp>

namespace kwk
{
  namespace __
  {
    template<typename T>
    concept collection_like = requires(T const& t) {
      typename T::value_type;
      typename T::source_type;
      { t.ndim };
      { t->kind() };
      { t->shape() };
    };

    // The collection's addressing mode : assoc iff the collection carries a finder option (its
    // `operator->()->finder()` resolves); index otherwise. The pack is the single honest source —
    // the shell's `operator[]` is generic and looks the same on both kinds, so the classification
    // never inspects the addressability expression.
    template<typename T>
    inline constexpr bool collection_associative_v =
        requires(T const& t) { t.operator->()->finder(); };

    template<typename T>
    inline constexpr bool collection_indexable_v =
        collection_like<T> && !collection_associative_v<T>;
  }

  namespace concepts
  {
    //====================================================================================================================
    /**
      @ingroup concepts
      @brief Concept specifying a collection whose storage is writable.

      A collection's storage is writable when `storage().data()` yields a mutable byte pointer.

      This is a *type-level* property : a const-borrowed backend (`shallow_blob<false>`) reports
      `std::byte const*` even through a non-const collection, so a read-only source can never be
      written, while owning/mutably-borrowed storage reports `std::byte*`.

      @see @ref container
    **/
    //====================================================================================================================
    template<typename Self>
    concept writable_storage = requires(Self&& self) {
      { self->storage().data() } -> std::same_as<std::byte*>;
    };

    //====================================================================================================================
    /**
      @ingroup concepts
      @brief Concept specifying a KIWAKU collection object.

      A KIWAKU collection is an indexable or associative value space. The concrete addressing
      mode is refined by `indexable_collection` and `associative_collection` below.

      ## Example:
      @include doc/concepts.cpp

      @see @ref container
    **/
    //====================================================================================================================
    template<typename T, typename... Opts>
    concept collection = kwk::__::collection_like<T> && (std::same_as<Opts, Opts> && ...);

    /*
      Indexable vs associative collections.

      A kwk collection either addresses values *by position* (an index tuple / neighbourhood — the
      indexable space) or *by a key* (a finder maps the key to a storage index — the associative
      space). The two addressing modes are carried by the option pack : an indexable pack carries
      the view geometry (no finder), an associative pack carries a finder option whose `->finder()`
      resolves. That single pack presence is the honest discriminator — the shell's `operator[]` is
      generic and looks the same on both kinds, so the concepts classify by *which* resolver the
      collection actually carries, never by the addressability expression.

      `indexable_collection` and `associative_collection` are therefore mutually exclusive : one
      collection holds exactly one addressing mode. `relational_collection` — a third, deferred
      design — is kept as the plain collection alias until its contract is specified.
    */
    //====================================================================================================================
    /**
      @ingroup concepts
      @brief Concept specifying a collection that addresses values by position.

      A type `T` models `kwk::concepts::indexable_collection` if it is a
      `kwk::concepts::collection` whose pack carries no finder option — values are read through
      an index tuple or neighbourhood.

      @see @ref container
    **/
    //====================================================================================================================
    template<typename T>
    concept indexable_collection =
        kwk::__::collection_like<T> && kwk::__::collection_indexable_v<T>;

    //====================================================================================================================
    /**
      @ingroup concepts
      @brief Concept specifying a collection that addresses values by key.

      A type `T` models `kwk::concepts::associative_collection` if it is a
      `kwk::concepts::collection` whose pack carries a finder option — a key is mapped to a
      storage index before read.

      @see @ref container
    **/
    //====================================================================================================================
    template<typename T>
    concept associative_collection =
        kwk::__::collection_like<T> && kwk::__::collection_associative_v<T>;

    //====================================================================================================================
    /**
      @ingroup concepts
      @brief Concept for the third (deferred) relational addressing mode.

      Kept as a plain `kwk::concepts::collection` alias until its contract is specified; it
      subsumes both the indexable and the associative spaces.

      @see @ref container
    **/
    //====================================================================================================================
    template<typename T>
    concept relational_collection = collection<T>; // deferred — kept as the plain collection alias
  }
}
