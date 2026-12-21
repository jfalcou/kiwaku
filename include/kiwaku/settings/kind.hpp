//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/detail/type_traits.hpp>

#include <cstddef>
#include <type_traits>

namespace kwk
{
  //====================================================================================================================
  /**
    @defgroup settings-kind  Container Data Type
    @ingroup settings
    @brief Components related to the data type of the container elements
  **/
  //====================================================================================================================

  namespace __
  {
    template<typename T> struct kind_option;

    struct kind_id : kumi::identifier<kind_id>
    {
      template<typename T> constexpr auto operator=(kind_option<T> const& cnst) const noexcept
      {
        return cnst;
      }

      friend constexpr auto to_str(kind_id) { return kwk::str {"Kind"}; }
    };

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief The option that `kwk::as` returns, which gives a kind to a collection

      The class is empty. Its member `kind()` returns the object itself, `kind_t` is the kind, and
      `itemsize` is the size of the kind in bytes. Two options compare equal when their kinds are
      the same type. The option is its own `kumi::field`, identified by `kwk::kind`. The builder
      stores it in the pack as the kind of the collection, which `t->kind()` returns for a
      collection `t`.

      @tparam T the kind.

      ## Example:
      @snippet{trimleft} doc/developer/options_internals.cpp kind_option
    **/
    //==================================================================================================================
    template<typename T> struct kind_option
    {
      using element_type    = T;
      using type            = kind_option<T>;
      using identifier_type = kind_id;
      using label_type      = __::label_constant<kwk::str {"Kind"}>;

      template<typename Self> constexpr auto&& operator()(this Self&& self, identifier_type const&)
      {
        using fwd_t = __::copy_cvref_t<Self, kind_option>;
        return kwk::__::forward_like<Self>(static_cast<fwd_t&>(self));
      }

      // A kind is a property over itself : `kind()` exposes its own value.
      template<typename Self>
      [[nodiscard]] KIWAKU_ABI constexpr decltype(auto) kind(this Self&& self) noexcept
      {
        using fwd_t = decltype(kwk::__::forward_like<Self>(std::declval<kind_option>()));
        return static_cast<fwd_t>(self);
      }

      static constexpr auto label() { return label_type::value; }

      using kind_t                   = T;
      static constexpr auto itemsize = sizeof(T);

      template<typename CharT, typename Traits>
      friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                           kind_option const&) noexcept
      {
        return os << "Kind : " << kumi::typer<T>();
      }
    };

    template<typename T> constexpr bool operator==(kind_option<T>, kind_option<T>) { return true; }

    template<typename T, typename U> constexpr bool operator==(kind_option<T>, kind_option<U>)
    {
      return false;
    }

    template<typename... Ts>
    using as_alignment = std::integral_constant<std::size_t, kumi::_::max(alignof(Ts)...)>;

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief The storage alignment of a kind: `alignof(T)`, or the largest alignment of a field
             for a record

      The builder gives this alignment to the allocator of an owned region, and to
      `kwk::stack_allocator` as its second argument for a region inside the table. A table's copy
      constructor allocates the new table's region with this alignment.

      @tparam T the kind.

      ## Example:
      @snippet{trimleft} doc/developer/options_internals.cpp kind_alignment_v
    **/
    //==================================================================================================================
    template<typename T> inline constexpr std::size_t kind_alignment_v = alignof(T);

    template<kumi::concepts::product_type T>
    inline constexpr std::size_t kind_alignment_v<T> = kumi::apply_traits_t<as_alignment, T>::value;
  }

  //====================================================================================================================
  /**
    @name Type settings helpers
    @{
  **/
  //====================================================================================================================

  //====================================================================================================================
  /**
    @ingroup settings-kind
    @brief Identifier for the kind setting for containers

    ## Example:
    @include doc/kind.cpp
  **/
  //====================================================================================================================
  inline constexpr __::kind_id                      kind = {};

  //====================================================================================================================
  /**
    @ingroup settings-kind
    @brief Helper to create type settings for KIWAKU containers

    @tparam T the type to be used within the container.
    @return a `kind_option<T>` setting, ready to pass as `kwk::kind = ...`.
    @see kind
  **/
  //====================================================================================================================
  template<typename T> constexpr __::kind_option<T> as(T = {}) { return {}; }

  //====================================================================================================================
  /**
    @}
  **/
  //====================================================================================================================

  //====================================================================================================================
  /**
    @name Pre-defined type settings
    @brief Ready-to-use type settings for common types
    @{
  **/
  //====================================================================================================================

  //====================================================================================================================
  /**
    @ingroup settings-kind
    @brief Pre-defined type settings for float
    @see kind
  **/
  //====================================================================================================================
  constexpr inline auto                             real32 = as<float>();

  //====================================================================================================================
  /**
    @ingroup settings-kind
    @brief Pre-defined type settings for double
    @see kind
  **/
  //====================================================================================================================
  constexpr inline auto                             real64 = as<double>();

  //====================================================================================================================
  /**
    @ingroup settings-kind
    @brief Pre-defined type settings for std::int8_t
    @see kind
  **/
  //====================================================================================================================
  constexpr inline auto                             int8   = as<std::int8_t>();

  //====================================================================================================================
  /**
    @ingroup settings-kind
    @brief Pre-defined type settings for std::int16_t
    @see kind
  **/
  //====================================================================================================================
  constexpr inline auto                             int16  = as<std::int16_t>();

  //====================================================================================================================
  /**
    @ingroup settings-kind
    @brief Pre-defined type settings for std::int32_t
    @see kind
  **/
  //====================================================================================================================
  constexpr inline auto                             int32  = as<std::int32_t>();

  //====================================================================================================================
  /**
    @ingroup settings-kind
    @brief Pre-defined type settings for std::int64_t
    @see kind
  **/
  //====================================================================================================================
  constexpr inline auto                             int64  = as<std::int64_t>();

  //====================================================================================================================
  /**
    @ingroup settings-kind
    @brief Pre-defined type settings for std::uint8_t
    @see kind
  **/
  //====================================================================================================================
  constexpr inline auto                             uint8  = as<std::uint8_t>();

  //====================================================================================================================
  /**
    @ingroup settings-kind
    @brief Pre-defined type settings for std::uint16_t
    @see kind
  **/
  //====================================================================================================================
  constexpr inline auto                             uint16 = as<std::uint16_t>();

  //====================================================================================================================
  /**
    @ingroup settings-kind
    @brief Pre-defined type settings for std::uint32_t
    @see kind
  **/
  //====================================================================================================================
  constexpr inline auto                             uint32 = as<std::uint32_t>();

  //====================================================================================================================
  /**
    @ingroup settings-kind
    @brief Pre-defined type settings for std::uint64_t
    @see kind
  **/
  //====================================================================================================================
  constexpr inline auto                             uint64 = as<std::uint64_t>();

  //====================================================================================================================
  /**
    @}
  **/
  //====================================================================================================================
}
