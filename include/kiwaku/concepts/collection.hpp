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
    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief Concept of a collection that the builder accepts as a source

      A type models the concept when it declares `value_type`, `source_type`, and a member `ndim`,
      and when `t->kind()` and `t->shape()` are valid expressions for an object `t` of the type.
      `kwk::collection` models the concept, which constrains these entities:
        - the source of a view over a collection.
        - the builder functions that read a collection source.
        - `kwk::concepts::collection`.

      ## Example:
      @snippet{trimleft} doc/developer/options_internals.cpp collection_like
    **/
    //==================================================================================================================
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

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief Is true when a collection computes its elements with a generator

      The trait is true when `t.operator->()->generator()` is a valid expression for an object `t`
      of the type. The pack of such a collection has a callable in place of a storage. When the
      trait is true, `kwk::collection` calls the callable with an element's slot and adds
      `kwk::callable` to the bag that `options()` returns. A collection without the trait reads its
      region at the slot instead.

      The builder also reads the trait for a collection given as a source. A view at an offset of
      a function-backed source receives a shifted callable, since the source has no pointer to
      move.

      @tparam T the collection type.

      ## Example:
      @snippet{trimleft} doc/developer/options_internals.cpp collection_function_backed_v
    **/
    //==================================================================================================================
    template<typename T>
    inline constexpr bool collection_function_backed_v =
        requires(T const& t) { t.operator->()->generator(); };

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief Whether a collection owns its elements: the member `owning` of its storage type,
             `false` without a storage

      A table has a storage with a heap or a stack backend, for which `owning` is true. A view
      borrows its region, and a generator has no storage. `borrowable` reads the trait for a
      collection that is not an lvalue.

      @tparam T the collection type.

      ## Example:
      @snippet{trimleft} doc/developer/options_internals.cpp owning_collection_v
    **/
    //==================================================================================================================
    template<typename T> inline constexpr bool owning_collection_v = false;

    template<typename T>
      requires(requires(T const& t) { t->storage(); })
    inline constexpr bool owning_collection_v<T> =
        std::remove_cvref_t<decltype(std::declval<T const&>()->storage())>::owning;

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief Is true when the type is an lvalue reference or a collection that does not own its
             elements, so that a view may borrow those elements

      The elements of a table that is not an lvalue are destroyed with it, whereas a view or a
      generator that is not an lvalue owns no element. For a type that is not borrowable, indexing
      with a partial index, slicing, and `kwk::get<I>` return an `expiring_view`. Given to the
      builder as a source, that view becomes a `collection_source_option` whose parameter
      `Expiring` is `true`.

      ## Example:
      @snippet{trimleft} doc/developer/options_internals.cpp borrowable
    **/
    //==================================================================================================================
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

      The storage is writable when `storage().data()` returns a `std::byte*`. A backend borrowed as
      `const` returns `std::byte const*`.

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
      @brief Concept specifying a **KIWAKU** collection object: an indexable or associative value
             space.

      A type models the concept when it declares `value_type`, `source_type`, and a member `ndim`,
      and when `t->kind()` and `t->shape()` are valid expressions for an object `t` of the type.
      The condition does not depend on `Opts`.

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

      A collection whose pack has no finder option: values are read through an index tuple or a
      neighborhood.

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

      A collection whose pack has a finder option: a key is mapped to a storage index before the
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

      Every indexable or associative collection satisfies it. Until its contract is specified, it
      is the plain `collection` alias.

      @see @ref container
    **/
    //====================================================================================================================
    template<typename T>
    concept relational_collection = collection<T>;
  }
}
