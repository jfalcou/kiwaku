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
#include <kiwaku/concepts/value.hpp>
#include <kiwaku/utility/accessor/base.hpp>
#include <kiwaku/utility/numeric/fixed.hpp>
#include <kumi/kumi.hpp>

#include <utility>

namespace kwk
{
  //====================================================================================================================
  /**
    @defgroup settings-base-index  Container Base Index
    @ingroup settings
    @brief Components related to the base index of the container
  **/
  //====================================================================================================================

  namespace __
  {
    struct base_index_id : kumi::identifier<base_index_id>
    {
      template<kwk::concepts::integral_arithmetic_value T> constexpr auto operator=(T v) const
      {
        using base_type = base_t<origin_value<T>()>;
        return kumi::field<base_index_id, base_type> {base_type {checked(v)}};
      }

      template<kwk::concepts::integral_arithmetic_value... T>
        requires(sizeof...(T) != 0)
      constexpr auto operator=(kumi::tuple<T...> const& origins) const
      {
        using base_type = base_t<origin_value<T>()...>;
        return kumi::field<base_index_id, base_type> {
            kumi::apply([](auto... o) { return base_type {checked(o)...}; }, origins)};
      }

      template<auto... Ns>
      constexpr auto
      operator=(kumi::field<base_index_id, base_t<Ns...>> const& option) const noexcept
      {
        return option;
      }

      friend constexpr auto to_str(base_index_id) { return kwk::str {"Base Index"}; }

    private:
      template<typename T> static consteval auto origin_value()
      {
        if constexpr(kwk::concepts::static_constant<T>)
        {
          static_assert(std::in_range<kwk::config::index_type>(T::value),
                        "[KIWAKU] - a base index is outside the range of kwk::config::index_type");
          return static_cast<kwk::config::index_type>(T::value);
        }
        else return kwk::_;
      }

      template<typename T> static constexpr T checked(T v)
      {
        if constexpr(!kwk::concepts::static_constant<T>)
          KIWAKU_ASSUME(std::in_range<kwk::config::index_type>(v),
                        "[KIWAKU] - a base index is outside the range of kwk::config::index_type");
        return v;
      }
    };
  }

  //====================================================================================================================
  /**
    @ingroup settings-base-index
    @brief Identifier for the base index setting for KIWAKU containers

    The base index of an axis is the coordinate of its first element, 0 by default. The option
    takes one base for every axis, or a `kumi::tuple` with one base per flat axis. Each base is a
    constant or an integer known at run time, and can be negative. A constant outside the range of
    `kwk::config::index_type` fails a `static_assert`, and passing an integer outside it is
    undefined behavior. A tuple whose size is neither 1 nor the number of flat axes fails a
    `static_assert` when the collection is built.

    ## Example:
    @include doc/base_index.cpp
  **/
  //====================================================================================================================
  inline constexpr __::base_index_id base_index    = {};

  //====================================================================================================================
  /**
    @ingroup settings-base-index
    @brief Pre-defined settings for 0-based indexing
    @see base_index
  **/
  //====================================================================================================================
  inline constexpr auto              c_index       = (base_index = fixed<0>);

  //====================================================================================================================
  /**
    @ingroup settings-base-index
    @brief Pre-defined settings for 1-based indexing
    @see base_index
  **/
  //====================================================================================================================
  inline constexpr auto              fortran_index = (base_index = fixed<1>);
}
