//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/concepts/collection.hpp>
#include <kiwaku/detail/abi.hpp>
#include <kiwaku/detail/type_traits.hpp>
#include <kiwaku/settings/source/source_option.hpp>

#include <kumi/kumi.hpp>

#include <type_traits>

namespace kwk
{
  namespace __
  {
    // Forward declaration : `config::preprocess_source` (above) names it in a qualified
    // template-id.
    template<kwk::__::collection_like C> struct collection_source_option;
  }

  namespace config
  {
    // A collection is a source in its own right : the option holds the collection itself (a
    // shallow, pointer-level copy — no deep copy) so a `kwk::view` / `kwk::table` built from it
    // derives its bag from the collection's own components (kind, the storage order recovered
    // from its stored layout, shape, the whole accessor pipeline) instead of re-stating them.
    // Only our own collections qualify : the by-pointer holder below needs the collection's
    // public accessors, which no foreign type provides. A function-backed (generator)
    // collection is a source too — it owns no addressable storage, so the built view stays
    // function-backed and a built table fills its fresh region from the callable.
    template<typename T>
      requires(kwk::__::collection_like<std::remove_cvref_t<T>>)
    struct preprocess_source<T>
    {
      template<typename Col> static constexpr auto from(Col&& col)
      {
        return kwk::__::collection_source_option<std::remove_reference_t<Col>> {&col};
      }
    };

    // Pass-through : an already-formed collection source option is carried as-is (a
    // `collection_bag` re-pointing re-emits the held collection through the same `source` slot).
    template<kwk::__::collection_like C> struct preprocess_source<__::collection_source_option<C>>
    {
      template<typename Opt> static constexpr auto from(Opt&& opt) { return KWK_FWD(opt); }
    };
  }

  namespace __
  {
    // A collection carried as a source option. `C` is the collection type *with its constness* :
    // the region borrowed through `data()` is read-only iff `C` is const-qualified. The
    // collection is held BY POINTER : the constructed view / table aliases its region either way
    // (a view borrows the bytes, a table copies them during construction), so the option adds no
    // lifetime of its own, and an owning (heap-blob) collection — whose copy is deleted — stays
    // a valid source.
    template<kwk::__::collection_like C> struct collection_source_option
    {
      // The held collection's own type (its constness included) : the type-level identity the
      // managed derivation keys on.
      using element_type    = C;
      using type            = collection_source_option<C>;
      using identifier_type = source_id;
      using label_type      = kumi::str;

      static constexpr label_type              label() { return kumi::str {"Source"}; }

      template<typename Self> constexpr auto&& operator()(this Self&& self, identifier_type const&)
      {
        using fwd_t = __::copy_cvref_t<Self, collection_source_option>;
        return std::forward_like<Self>(static_cast<fwd_t&>(self));
      }

      // The single member read of the option : the held collection, its constness `C`'s
      // (independent of the option object's constness — the option is read through a const
      // reference in the builder, but a mutable collection still borrows a writable region).
      // The builder goes through this accessor alone — `col_` is only ever read here.
      constexpr C& collection() const noexcept { return *col_; }

      C*           col_;
    };

    // The identifier a slot names (its `identifier_type`) : the single fact the option protocol
    // keys its routing on. A void (an absent slot) names no identifier.
    template<typename T> struct slot_id_of_t
    {
      using type = typename std::remove_cvref_t<T>::identifier_type;
    };
    template<> struct slot_id_of_t<void>
    {
      using type = void;
    };
    template<typename T> using slot_id_of = typename slot_id_of_t<std::remove_cvref_t<T>>::type;

    // The option that holds a collection (as opposed to the byte-region source options) : the
    // `source` identifier plus the `collection()` accessor that only a collection option names.
    // A byte-region source (a pointer / array / range / IL option) names `source_id` too, but
    // exposes no `collection()`, so the accessor requirement is the discriminator. A void (an
    // absent slot) is not a collection source.
    template<typename T>
    concept is_collection_source_option =
        std::is_same_v<slot_id_of<T>, source_id> && requires(T const& t) { t.collection(); };

  }

  // The region a view / table built from a collection borrows : the collection's own storage
  // bytes, read through the collection's public member access — the option's `collection()`
  // accessor, then the collection's own `->storage().data()`. A function-backed collection owns
  // no storage, so the overload is simply not formed for it.
  template<kwk::__::collection_like C>
    requires(requires(C& c) { c->storage().data(); })
  constexpr auto source_pointer(__::collection_source_option<C> const& src) noexcept
  {
    return src.collection()->storage().data();
  }

  // The shape a view / table built from a collection derives : the collection's own shape (the
  // builder instantiates `src.transform(shape_of)` for every source, collection included).
  template<kwk::__::collection_like C>
  constexpr auto shape_of(__::collection_source_option<C> const& src) noexcept
  {
    return src.collection()->shape();
  }
} // namespace kwk
