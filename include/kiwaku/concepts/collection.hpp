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

    // Associative iff the pack carries a finder (`operator->()->finder()` resolves) ; classified
    // from the pack, never the addressability expression.
    template<typename T>
    inline constexpr bool collection_associative_v =
        requires(T const& t) { t.operator->()->finder(); };

    template<typename T>
    inline constexpr bool collection_indexable_v =
        collection_like<T> && !collection_associative_v<T>;

    //! @ingroup kiwaku_developer_builder
    //! @brief Whether a collection computes its elements with a generator, which is the case when
    //!        `t->generator()` is a valid expression
    template<typename T>
    inline constexpr bool collection_function_backed_v =
        requires(T const& t) { t.operator->()->generator(); };

    //! @ingroup kiwaku_developer_builder
    //! @brief Whether a collection owns its elements: the member `owning` of the type of its
    //!        storage, `false` without a storage
    template<typename T> inline constexpr bool owning_collection_v = false;

    template<typename T>
      requires(requires(T const& t) { t->storage(); })
    inline constexpr bool owning_collection_v<T> =
        std::remove_cvref_t<decltype(std::declval<T const&>()->storage())>::owning;

    //! @ingroup kiwaku_developer_builder
    //! @brief Whether a view may borrow the elements of a collection: the type is an lvalue
    //!        reference, or the collection does not own its elements
    template<typename T>
    concept borrowable =
        std::is_lvalue_reference_v<T> || !owning_collection_v<std::remove_cvref_t<T>>;
  }

  namespace concepts
  {
    //====================================================================================================================
    /**
      @ingroup concepts
      @brief Concept specifying a collection whose storage is writable.

      Writable when `storage().data()` yields a mutable `std::byte*`; a const-borrowed backend
    reports `std::byte const*`.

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
      @brief Concept specifying a KIWAKU collection object : an indexable or associative value
    space.

      ## Example:
      @include doc/concepts.cpp

      @see @ref container
    **/
    //====================================================================================================================
    template<typename T, typename... Opts>
    concept collection = kwk::__::collection_like<T> && (std::same_as<Opts, Opts> && ...);

    // Indexable and associative addressing are mutually exclusive: one mode per collection.
    //====================================================================================================================
    /**
      @ingroup concepts
      @brief Concept specifying a collection that addresses values by position.

      A collection whose pack carries no finder option : values are read through an index tuple or
    neighbourhood.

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

      A collection whose pack carries a finder option : a key is mapped to a storage index before
    read.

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

      Subsumes both addressing spaces ; kept as the plain `collection` alias until its contract is
    specified.

      @see @ref container
    **/
    //====================================================================================================================
    template<typename T>
    concept relational_collection = collection<T>;
  }
}
