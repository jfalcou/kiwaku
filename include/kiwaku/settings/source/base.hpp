//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/fwd.hpp>
#include <kiwaku/concepts/collection.hpp>
#include <kiwaku/detail/type_traits.hpp>
#include <kiwaku/settings/source.hpp>

#include <cstddef>
#include <type_traits>

namespace kwk
{
  namespace __
  {
    // Forward declaration : `config::preprocess_base` (above) names it in a qualified template-id.
    template<kwk::__::collection_like C> struct base_option;
  }

  namespace config
  {
    // A base is a collection a managed view / table is built OVER. Only our own collections
    // qualify : the by-pointer-with-protocol holder below needs the collection's public
    // accessors, which no foreign type provides.
    template<typename T> struct preprocess_base
    {
    };

    // A collection is a valid base : the option holds the collection itself (a shallow,
    // pointer-level copy of its blob base — no deep copy) so a `kwk::view` / `kwk::table` over
    // it can derive its managed bag from the base's own components (`options_of` in
    // `builder.hpp`) instead of re-stating them. The region's mutability is the held
    // collection's constness : a const collection borrows a read-only region, a mutable one a
    // writable one. A function-backed (generator) collection owns no addressable storage, so
    // the probe fails and it is not a base.
    template<typename T>
      requires(kwk::__::collection_like<std::remove_cvref_t<T>> &&
               requires(T const& c) { c->storage().data(); })
    struct preprocess_base<T>
    {
      template<typename Col> static constexpr auto from(Col&& col)
      {
        return kwk::__::base_option<std::remove_reference_t<Col>> {&col};
      }
    };
  }

  namespace __
  {
    // The identifier of the `kwk::base` setting : built only from a collection, so the deleted
    // catch-all `operator=` rejects every other source of the assignment.
    struct base_id : kumi::identifier<base_id>
    {
      template<typename T>
      constexpr auto operator=(T&& t) const
          noexcept(noexcept(config::preprocess_base<T>::from(KWK_FWD(t))))
        requires(requires { config::preprocess_base<T>::from(KWK_FWD(t)); })
      {
        return config::preprocess_base<T>::from(KWK_FWD(t));
      }

      template<typename T> constexpr auto operator=(T&& t) const = delete;

      friend constexpr auto               to_str(base_id) { return kumi::str {"Base"}; }
    };

    // A collection carried as a base option. `C` is the collection type *with its constness* :
    // the region borrowed through `data()` is read-only iff `C` is const-qualified. The base is
    // held BY POINTER : the constructed view / table aliases the base's region either way (a
    // view borrows the bytes, a table copies them during construction), so the option adds no
    // lifetime of its own, and an owning (heap-blob) base — whose copy is deleted — stays a
    // valid base.
    template<kwk::__::collection_like C> struct base_option
    {
      // The held collection's own type (its constness included) : the type-level identity the
      // managed derivation keys on.
      using element_type    = C;
      using type            = base_option<C>;
      using identifier_type = base_id;
      using label_type      = kumi::str;

      static constexpr label_type              label() { return kumi::str {"Base"}; }

      template<typename Self> constexpr auto&& operator()(this Self&& self, identifier_type const&)
      {
        using fwd_t = __::copy_cvref_t<Self, base_option>;
        return std::forward_like<Self>(static_cast<fwd_t&>(self));
      }

      // The single member read of the option : the held collection, its constness `C`'s
      // (independent of the option object's constness — the option is read through a const
      // reference in the builder, but a mutable collection still borrows a writable region).
      // The builder goes through this accessor alone — `col_` is only ever read here.
      constexpr C& base() const noexcept { return *col_; }

      C*           col_;
    };
  }

  //====================================================================================================================
  /**
    @ingroup settings-source
    @brief Identifier for the base setting of a managed view / table

    Identifies the base setting for KIWAKU containers : a `kwk::collection` a `kwk::view` /
    `kwk::table` is built over. Where `kwk::source` names a byte region (pointer, array, range,
    ...) to borrow or copy from, `kwk::base` names a collection whose own components (kind,
    storage order, shape, traversal) the built view / table derives its bag from.

    ## Example:
    @include doc/source.cpp
  **/
  //====================================================================================================================
  inline constexpr __::base_id base {};

  // The region a managed view / table borrows : the base's own storage bytes, read through the
  // collection's public member access — the option's `base()` accessor, then the collection's
  // own `->storage().data()`.
  template<kwk::__::collection_like C>
  constexpr auto source_pointer(__::base_option<C> const& src) noexcept
  {
    return src.base()->storage().data();
  }
} // namespace kwk
