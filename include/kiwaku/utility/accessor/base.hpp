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
#include <kiwaku/concepts/extent.hpp>
#include <kiwaku/traits/dimension.hpp>

#include <kumi/kumi.hpp>

#include <concepts>
#include <cstddef>
#include <type_traits>
#include <utility>

namespace kwk::__
{
  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_accessor
    @brief The base index that a pipeline subtracts from each coordinate

    `kwk::pipeline` subtracts the base from each coordinate of a position after the continuous
    stage, and the boundary and the sink receive coordinates counted from 0. Unless the option
    `kwk::base_index` is 0 on every axis and known at compile time, the
    [builder](@ref kwk_dev_builder) appends a `base_t` to the stages as the final template argument
    of the pipeline. A pipeline without a base index has the empty `base_t<>`, whose base is 0.

    A `base_t` has one base, which applies to every axis, or one base per flat axis. A base known
    at compile time is a template argument and takes no storage, and a base written `kwk::_` is
    stored at run time in a `kwk::config::size_type`.

    @tparam Ns the base of each flat axis, or a single base.

    ## Example:
    @snippet{trimleft} doc/developer/accessor_internals.cpp base_t
  **/
  //====================================================================================================================
  template<concepts::deep_extent auto... Ns> struct base_t : __::as_sequence_t<Ns...>
  {
    using storage_type = __::as_sequence_t<Ns...>;

    constexpr base_t() = default;

    //==================================================================================================================
    /**
      @brief Builds the bases from one value per template argument

      The constructor takes part in overload resolution when each value is a `kwk::_`, a constant
      equal to its template argument, or an integer for a template argument `kwk::_`.
    **/
    //==================================================================================================================
    template<concepts::extent... S>
      requires(sizeof...(S) == sizeof...(Ns) &&
               storage_type::template follow_mapping<kumi::tuple<S...>>())
    constexpr base_t(S... s)
        : storage_type {s...}
    {
    }

    //==================================================================================================================
    /**
      @brief Returns the stored bases as the `kwk::__::compressed_tuple` that the kumi algorithms
             read
    **/
    //==================================================================================================================
    constexpr storage_type const& self() const { return static_cast<storage_type const&>(*this); }

    //==================================================================================================================
    /**
      @brief Returns the base of each of `N` flat axes

      A single base is repeated on every axis, and `base_t<>` gives 0 on every axis. A `base_t`
      with several bases fails a `static_assert` unless it has `N` of them.

      @tparam N the number of flat axes.
      @return a `kumi::tuple` of `N` values of type `kwk::config::index_type`.
    **/
    //==================================================================================================================
    template<std::size_t N> constexpr auto origins() const
    {
      static_assert(sizeof...(Ns) <= 1 || sizeof...(Ns) == N,
                    "[KIWAKU] - a base index has one origin, or one origin per axis");
      return [ & ]<std::size_t... I>(std::index_sequence<I...>)
      {
        if constexpr(sizeof...(Ns) == 0)
          return kumi::tuple {((void)I, kwk::config::index_type {0})...};
        else
          return kumi::tuple {
              static_cast<kwk::config::index_type>(get<(sizeof...(Ns) == 1 ? 0 : I)>(self()))...};
      }(std::make_index_sequence<N> {});
    }

    //==================================================================================================================
    /**
      @brief Returns the bases of the flat axes past the first `K`

      A partial index of a collection removes its first `K` flat axes, and the inner view keeps the
      bases of the others. A single base applies to every axis and is returned unchanged.

      @tparam K the number of flat axes that the partial index removes.
      @return a `kwk::__::base_t`.
    **/
    //==================================================================================================================
    template<std::size_t K> constexpr auto tail() const
    {
      if constexpr(sizeof...(Ns) <= 1) return *this;
      else
        return [ & ]<std::size_t... J>(std::index_sequence<J...>)
        {
          return kwk::__::base_t {get<K + J>(self())...};
        }(std::make_index_sequence<sizeof...(Ns) - K> {});
    }
  };

  template<concepts::extent... S> base_t(S...) -> base_t<as_dimension_v<std::remove_cvref_t<S>>...>;

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_accessor
    @brief Whether a type is a `kwk::__::base_t`

    ## Example:
    @snippet{trimleft} doc/developer/accessor_internals.cpp is_base_v
  **/
  //====================================================================================================================
  template<typename B> inline constexpr bool                       is_base_v                = false;

  template<concepts::deep_extent auto... Ns> inline constexpr bool is_base_v<base_t<Ns...>> = true;

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_accessor
    @brief Whether a base is 0 on every axis and known at compile time

    The [builder](@ref kwk_dev_builder) appends no `base_t` to a pipeline when this trait is true
    for the value of the option `kwk::base_index`.

    ## Example:
    @snippet{trimleft} doc/developer/accessor_internals.cpp is_zero_base_v
  **/
  //====================================================================================================================
  template<typename B> inline constexpr bool                       is_zero_base_v           = false;

  template<std::integral auto... Ns>
  inline constexpr bool is_zero_base_v<base_t<Ns...>> = ((Ns == 0) && ...);
}
