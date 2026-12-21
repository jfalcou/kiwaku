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

      `kwk::source = data` calls `kwk::config::preprocess_source<T>::from(data)`, where `T` is the
      type that the compiler deduces for the forwarding reference: `X&` for an lvalue of type `X`,
      and `X` for an rvalue. The result is the value of the option:
        - for a memory source, the [base bag](@ref kwk_dev_builder_sources) of the source, which
          contains a source option of its own.
        - for a collection, the `collection_source_option` of the collection.

      The assignment is deleted for a type without a specialization of
      `kwk::config::preprocess_source`.

      The constant `kwk::source` is an instance of the class. A source option has the class as its
      `identifier_type`, and the builder looks up the source of a bag by this identifier.

      ## Example:
      @snippet{trimleft} doc/developer/options_internals.cpp source_id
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
    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief Is true when a source is a temporary that owns its elements

      The primary template is `false`. **KIWAKU** specializes it with these values:
        - for `array_option<R>` and `range_option<R>`: `true` unless `R` models
          `std::ranges::borrowed_range`.
        - for `collection_source_option<C, true>`: `true`.

      An rvalue `std::vector` or `std::array` therefore expires, whereas an rvalue `std::span` does
      not. The value for an option `kwk::source = x` is the value for its base bag. The value for a
      bag is the value for the source option that the bag contains.

      Only a table accepts an expiring source, since the constraints of `kwk::view` and of the
      builder exclude it unless the bag owns its region.

      @tparam T the type of a source option, of an option `kwk::source = x`, or of a bag.

      ## Example:
      @snippet{trimleft} doc/developer/options_internals.cpp expiring_source_v
    **/
    //==================================================================================================================
    template<typename T> inline constexpr bool expiring_source_v = false;
  }
}
