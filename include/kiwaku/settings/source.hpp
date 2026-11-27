//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/concepts/range.hpp>
#include <kiwaku/detail/detail.hpp>

namespace kwk
{
  namespace config
  {
    template<typename T> struct preprocess_source
    {
    };
  }

  //====================================================================================================================
  /**
    @defgroup settings-source  Container Source
    @ingroup settings
    @brief Components related to the source of the container
  **/
  //====================================================================================================================
  namespace __
  {
    struct source_id : kumi::identifier<source_id>
    {
      template<typename T>
      constexpr auto operator=(T&& t) const
          noexcept(noexcept(config::preprocess_source<T>::from(KWK_FWD(t))))
        requires(requires { config::preprocess_source<T>::from(KWK_FWD(t)); })
      {
        return config::preprocess_source<T>::from(KWK_FWD(t));
      }

      template<typename T> constexpr auto operator=(T&& t) const = delete;

      friend constexpr auto               to_str(source_id) { return kumi::str {"Source"}; }
    };

    template<typename T> struct source_option
    {
      using element_type    = T;
      using type            = source_option<T>;
      using identifier_type = source_id;
      using label_type      = kumi::str;
      using pointer         = std::add_pointer_t<T>;

      static constexpr label_type label() { return kumi::str {"Source"}; }

      constexpr auto              data() const { return data_; }

      constexpr auto              data() { return data_; }

      pointer                     data_;
    };
  }

  //====================================================================================================================
  /**
    @ingroup settings-source
    @brief Identifier for the source setting for containers

    Identifies the source setting for KIWAKU containers, which specifies the source of the data for
    the container.

    ## Example:
    @include doc/source.cpp
  **/
  //====================================================================================================================
  inline constexpr __::source_id source {};
}

#include <kiwaku/settings/source/pointer_source.hpp>
#include <kiwaku/settings/source/array_source.hpp>
#include <kiwaku/settings/source/range_source.hpp>
#include <kiwaku/settings/source/tuple_source.hpp>
#include <kiwaku/settings/source/callable_source.hpp>
#include <kiwaku/settings/source/initializer_list_source.hpp>
#include <kiwaku/settings/source/collection_source.hpp>
