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
#include <kiwaku/settings/options.hpp>

#include <kumi/kumi.hpp>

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
    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief Identifier of the option that names the source of a collection

      `kwk::source = data` calls `kwk::config::preprocess_source<T>::from(data)` and stores the
      result as the value of the option. The assignment is deleted for a type without that
      specialization.
    **/
    //==================================================================================================================
    struct source_id : kumi::identifier<source_id>
    {
      // The source's base bag (the `kwk::options` a `preprocess_source<T>::from` returns — a
      // collection source returns its held option instead) rides the `source` slot wrapped in a
      // `kumi::field` : the builder reads the payload and merges the user's bag over the base
      // facts.
      template<typename T>
      constexpr auto operator=(T&& t) const
          noexcept(noexcept(config::preprocess_source<T>::from(KIWAKU_FWD(t))))
        requires(requires { config::preprocess_source<T>::from(KIWAKU_FWD(t)); })
      {
        using payload_t =
            std::remove_cvref_t<decltype(config::preprocess_source<T>::from(KIWAKU_FWD(t)))>;
        return kumi::field<source_id, payload_t> {
            config::preprocess_source<T>::from(KIWAKU_FWD(t))};
      }

      template<typename T> constexpr auto operator=(T&& t) const = delete;

      friend constexpr auto               to_str(source_id) { return kwk::str {"Source"}; }
    };

    template<typename T> struct source_option
    {
      using element_type    = T;
      using type            = source_option<T>;
      using identifier_type = source_id;
      using label_type      = __::label_constant<kwk::str {"Source"}>;
      using pointer         = std::add_pointer_t<T>;

      static constexpr auto label() { return label_type::value; }

      constexpr auto        data() const { return data_; }

      constexpr auto        data() { return data_; }

      pointer               data_;
    };
  }

  //====================================================================================================================
  /**
    @ingroup settings-source
    @brief Identifier for the source setting for containers

    ## Example:
    @include doc/source.cpp
  **/
  //====================================================================================================================
  inline constexpr __::source_id source {};

  namespace __
  {
    //! @ingroup kiwaku_developer_builder
    //! @brief Whether a source is a temporary that owns its elements, which a table alone accepts
    template<typename T> inline constexpr bool expiring_source_v = false;
  }
}
