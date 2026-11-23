//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/configuration.hpp>
#include <kiwaku/detail/detail.hpp>

#include <kiwaku/detail/settings.hpp>
#include <kiwaku/traits/stage_traits.hpp>

#include <array>

#include <kumi/kumi.hpp>

namespace kwk
{
  namespace __
  {
    //====================================================================================================================
    // finder_id — identifier for the finder option
    //====================================================================================================================
    struct finder_id : kumi::identifier<finder_id>
    {
      template<typename T> constexpr auto operator=(T&& value) const noexcept
      {
        return KWK_FWD(value);
      }

      friend constexpr auto to_str(finder_id) { return kumi::str {"Finder"}; }
    };

    //====================================================================================================================
    // associative_option<T> — wraps a finder strategy into the option system
    //====================================================================================================================
    template<typename T> struct associative_option : T
    {
      using element_type    = T;
      using type            = associative_option<T>;
      using identifier_type = finder_id;
      using label_type      = kumi::str;

      //==================================================================================================================
      // type alias exposed to the user
      //==================================================================================================================
      using key_type        = typename T::key_type;
      using index_type      = typename T::index_type;

      //==================================================================================================================
      // metadata
      //==================================================================================================================
      static constexpr auto label() noexcept { return label_type {"associative"}; }

      static constexpr auto name() noexcept { return T::name(); }

      //==================================================================================================================
      // property accessors : the option is its own value (the `layout_t` pattern) —
      // `operator()(finder_id)` re-identifies it in a properties pack, and `finder()` returns the
      // option itself, so a collection carrying a finder reaches the strategy through
      // `->finder().resolve(key)`.
      //==================================================================================================================
      template<typename Self> constexpr auto&& operator()(this Self&& self, identifier_type const&)
      {
        using assoc_t = __::copy_cvref_t<Self, associative_option>;
        return std::forward_like<Self>(static_cast<assoc_t&>(self));
      }

      template<typename Self> constexpr auto&& finder(this Self&& self) noexcept
      {
        using assoc_t = __::copy_cvref_t<Self, associative_option>;
        return std::forward_like<Self>(static_cast<assoc_t&>(self));
      }
    };

    //====================================================================================================================
    // lookup<Key, N> — default finder strategy: key → index mapping via kumi::find
    //
    // Stores a sorted key sequence and a fallback index.
    // resolve(key) performs a linear search; returns index_type directly.
    // On miss, returns the fallback index (self-responsible — no maybe<T>, no fallback logic).
    // The looked-up index is a flat element offset : the position domain.
    //====================================================================================================================
    template<typename Key, std::size_t N> struct lookup
    {
      //================================================================================================================
      // Types
      //================================================================================================================
      using key_type     = Key;
      using index_type   = kwk::config::position_type;
      using storage_type = std::array<Key, N>;

      //================================================================================================================
      // Storage
      //================================================================================================================
      storage_type keys;
      index_type   fallback;

      //================================================================================================================
      // Construction
      //================================================================================================================
      constexpr lookup(storage_type const& keys_, index_type fallback_) noexcept
          : keys(keys_)
          , fallback(fallback_)
      {
      }

      //================================================================================================================
      // resolve — key → index lookup
      //
      // Returns index_type directly: the found index if present, fallback otherwise.
      // Self-responsible — no maybe<T> return, no fallback logic in the accessor.
      //================================================================================================================
      template<typename K>
      [[nodiscard]]
      constexpr index_type resolve(K const& key) const noexcept
      {
        std::size_t idx = kumi::locate(keys, [ &key ](auto const& k) { return k == key; });
        return idx < N ? static_cast<index_type>(idx) : fallback;
      }

      //================================================================================================================
      // Metadata
      //================================================================================================================
      static constexpr auto name() noexcept { return kumi::str {"lookup"}; }
    };
  } // namespace __

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Factory for an associative (key-addressable) finder option.

    `kwk::associative(keys, fallback)` wraps a sequence of keys and a default index into a finder
    stage. Passing it as a setting routes a collection's storage through a key -> index lookup, so
    the resulting space is an `associative_collection` addressed by key rather than by position.
    `resolve(key)` returns the matched index or `fallback` on a miss.

    Usage:
      kwk::table(kwk::source = ref, kwk::of_shape = kwk::shape{3_c}, kwk::finder =
      kwk::associative(keys))

    The keys sequence must match the collection's product dimension size.

    @tparam Key the key type.
    @tparam N the number of keys.
    @param keys the sorted sequence of lookup keys.
    @param fallback the index returned when a key is not found (default 0).
    @return an associative finder option usable as `kwk::finder`.

    ## Example:
    @include doc/finder.cpp
  **/
  //====================================================================================================================
  template<typename Key, std::size_t N>
  [[nodiscard]]
  constexpr auto associative(std::array<Key, N> const&  keys,
                             kwk::config::position_type fallback = 0) noexcept
  {
    return __::associative_option<__::lookup<Key, N>> {
        {keys, fallback}
    };
  }

  // Finder detection. False by default (stage_traits.hpp); associative options opt in here via
  // partial specialization of the variable template.
  template<typename T> inline constexpr bool is_finder_v<kwk::__::associative_option<T>> = true;

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Resolve a key through the first finder stage of a rules tuple.

    Calls `resolve(key)` on the leading stage when it is a finder, returning its index (or the
    finder's fallback on a miss); `0` when the tuple carries no finder stage.

    @tparam Key the key type.
    @tparam Rules the rules tuple type.
    @param key the key to resolve.
    @param rules the rules tuple whose leading stage is the finder.
    @return the resolved index (`0` when the tuple carries no finder stage).
  **/
  //====================================================================================================================
  template<typename Key, typename Rules> constexpr auto find_key(Key const& key, Rules const& rules)
  {
    if constexpr(kumi::size_v<Rules> > 0 && is_finder_v<kumi::element_t<0, Rules>>)
      return kumi::get<0>(rules).resolve(key);
    else return std::size_t {0};
  }

} // namespace kwk
