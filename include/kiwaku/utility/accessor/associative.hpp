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
        return KIWAKU_FWD(value);
      }

      friend constexpr auto to_str(finder_id) { return kwk::str {"Finder"}; }
    };

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_accessor
      @brief Option that gives a finder to a collection

      The class derives from the finder and adds the members of an
      [option](@ref kwk_dev_builder_options): the identifier of `kwk::finder`, a label, and the
      member `finder()`, which returns the object itself. `kwk::associative` returns an object of
      this class over a `lookup`, and `kwk::is_finder_v` is true for the class.

      The object is a component of the collection beside the pipeline, and a read by key calls no
      stage. The collection resolves the first index given to `operator[]` with
      `finder().resolve(key)`, even when that index is a floating-point value. A collection built
      over an associative collection takes its finder. Building it with `kwk::finder` or
      `kwk::offset` does not compile.

      @tparam T the finder type, which defines `key_type`, `index_type`, and `name()`.

      ## Example:
      @snippet{trimleft} doc/developer/accessor_internals.cpp associative_option
    **/
    //==================================================================================================================
    template<typename T> struct associative_option : T
    {
      using element_type    = T;
      using type            = associative_option<T>;
      using identifier_type = finder_id;
      using label_type      = __::label_constant<kwk::str {"associative"}>;

      //==================================================================================================================
      // type alias exposed to the user
      //==================================================================================================================
      using key_type        = typename T::key_type;
      using index_type      = typename T::index_type;

      //==================================================================================================================
      // metadata
      //==================================================================================================================
      static constexpr auto                    label() noexcept { return label_type::value; }

      static constexpr auto                    name() noexcept { return T::name(); }

      //==================================================================================================================
      // The option is its own value (the `layout` pattern) : `finder()` yields itself.
      //==================================================================================================================
      template<typename Self> constexpr auto&& operator()(this Self&& self, identifier_type const&)
      {
        using assoc_t = __::copy_cvref_t<Self, associative_option>;
        return kwk::__::forward_like<Self>(static_cast<assoc_t&>(self));
      }

      template<typename Self> constexpr auto&& finder(this Self&& self) noexcept
      {
        using assoc_t = __::copy_cvref_t<Self, associative_option>;
        return kwk::__::forward_like<Self>(static_cast<assoc_t&>(self));
      }
    };

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_accessor
      @brief Finder resolving a key by a linear search in an array of keys

      `resolve` compares its argument with each key in turn by `==`, and returns the index of the
      first equal key, or `fallback` when no key is equal. The collection reads the element at
      that slot, so each key designates the element whose slot is its own index.
      `kwk::associative` uses this class to build the only [finder](@ref kwk_dev_accessor_finder)
      that the library defines. The [builder](@ref kwk_dev_builder) checks the number of keys and
      the fallback against the size of the collection with `kwk::__::check_finder`.

      @tparam Key the key type.
      @tparam N the number of keys.

      ## Example:
      @snippet{trimleft} doc/developer/accessor_internals.cpp lookup
    **/
    //==================================================================================================================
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
      // resolve — key -> index : the found index, fallback on miss (no maybe<T>).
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
      static constexpr auto name() noexcept { return kwk::str {"lookup"}; }
    };
  } // namespace __

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Factory for an associative (key-addressable) finder option.

    `resolve(key)` returns the index of the first key equal to `key`, or `fallback` on a miss. The
    keys have no required order.

    The index is a position in the memory of the collection, in elements. Under the default stride,
    it is the index of the element.

    A collection has at least as many elements as its finder has keys, and the fallback is less than
    this number of elements. The behavior is undefined otherwise. An empty collection accepts any
    fallback, since no key reads an element of it.

    @tparam Key the key type.
    @tparam N the number of keys.
    @param keys the lookup keys, in the order of the elements.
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

  // Finder detection : associative options opt in via partial specialization (false by default).
  template<typename T> inline constexpr bool is_finder_v<kwk::__::associative_option<T>> = true;

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Resolve a key through the first finder stage of a rules tuple.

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
