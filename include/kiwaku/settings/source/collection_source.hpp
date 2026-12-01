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
    // Forward-declared : `config::preprocess_source` names it in a qualified template-id.
    template<kwk::__::collection_like C> struct collection_source_option;
  }

  namespace config
  {
    // The option holds the collection itself (shallow) : only own collections qualify — the holder
    // needs the public accessors.
    template<typename T>
      requires(kwk::__::collection_like<std::remove_cvref_t<T>>)
    struct preprocess_source<T>
    {
      template<typename Col> static constexpr auto from(Col&& col)
      {
        return kwk::__::collection_source_option<std::remove_reference_t<Col>> {&col};
      }
    };

    // Pass-through : an already-formed collection option is carried as-is.
    template<kwk::__::collection_like C> struct preprocess_source<__::collection_source_option<C>>
    {
      template<typename Opt> static constexpr auto from(Opt&& opt) { return KWK_FWD(opt); }
    };
  }

  namespace __
  {
    // BY-POINTER hold : no own lifetime (owning, deleted-copy collections stay valid sources) ; `C`
    // carries constness.
    template<kwk::__::collection_like C> struct collection_source_option
    {
      // The held type, constness included : the identity the bag derivation keys on.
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

      // The constness is `C`'s, not the option's : a const option still borrows a writable region
      // if `C` is mutable.
      constexpr C& collection() const noexcept { return *col_; }

      C*           col_;
    };

    // A slot's `identifier_type` : the routing key of the option protocol ; `void` (absent) names
    // none.
    template<typename T> struct slot_id_of_t
    {
      using type = typename std::remove_cvref_t<T>::identifier_type;
    };
    template<> struct slot_id_of_t<void>
    {
      using type = void;
    };
    template<typename T> using slot_id_of = typename slot_id_of_t<std::remove_cvref_t<T>>::type;

    // A source option that also names `collection()` : byte-region sources name `source_id` too, so
    // the accessor is the discriminator.
    template<typename T>
    concept is_collection_source_option =
        std::is_same_v<slot_id_of<T>, source_id> && requires(T const& t) { t.collection(); };

  }

  // The borrowed region : the collection's own storage bytes via `->storage().data()` ; not formed
  // for a function-backed collection (no storage).
  template<kwk::__::collection_like C>
    requires(requires(C& c) { c->storage().data(); })
  constexpr auto source_pointer(__::collection_source_option<C> const& src) noexcept
  {
    return src.collection()->storage().data();
  }

  // The collection's own shape (the builder transforms every source with `shape_of`).
  template<kwk::__::collection_like C>
  constexpr auto shape_of(__::collection_source_option<C> const& src) noexcept
  {
    return src.collection()->shape();
  }
} // namespace kwk
