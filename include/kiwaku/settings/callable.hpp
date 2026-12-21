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
#include <kiwaku/traits/stage_traits.hpp>

#include <kumi/kumi.hpp>

#include <concepts>
#include <cstddef>
#include <type_traits>
#include <utility>

namespace kwk
{
  namespace __
  {
    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief The callable of a view that starts at an offset in a collection with a generator

      The call adds the offset to its index and calls the wrapped callable with the sum: such a
      view has no pointer to move to its first element. The builder wraps a function-backed
      source's callable in it when the bag contains `kwk::offset`. A slice and a partial index of a
      generator add that option.

      @tparam C the type of the wrapped callable, called with a `kwk::config::position_type`.

      ## Example:
      @snippet{trimleft} doc/developer/options_internals.cpp offset_callable
    **/
    //==================================================================================================================
    template<typename C> struct offset_callable : private C
    {
      // Derived against `position_type`, the argument the read path invokes with.
      using value_type = std::remove_cvref_t<std::invoke_result_t<C&, kwk::config::position_type>>;

      constexpr offset_callable(C c, kwk::config::position_type off)
          : C(std::move(c))
          , offset_(off)
      {
      }

      template<std::integral Index>
      constexpr value_type operator()(Index index) const
          noexcept(noexcept(std::declval<C const&>()(std::declval<kwk::config::position_type>())))
      {
        return static_cast<C const&>(*this)(static_cast<kwk::config::position_type>(index) +
                                            offset_);
      }

      kwk::config::position_type offset_;
    };

    template<typename C> struct callable_option;

    struct callable_id : kumi::identifier<callable_id>
    {
      template<typename C> constexpr auto operator=(C const& c) const noexcept
      {
        return callable_option<C> {c};
      }

      friend constexpr auto to_str(callable_id) { return kwk::str {"Callable"}; }
    };

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief The `kwk::callable` option, and the component that computes a generator's elements

      The callable is a private base class of the option. The member `generator()` returns a copy
      of the callable, and `value_type` is the type that the callable returns for a
      `kwk::config::position_type`, without its reference and its qualifiers.

      `kwk::callable = f` returns the option. The builder stores the option in a function-backed
      collection's pack, and takes the option's `value_type` as the collection's kind when the bag
      has no `kwk::kind`. Reading an element of that collection calls the result of `generator()`
      with the element's slot.

      @tparam C the callable's type.

      ## Example:
      @snippet{trimleft} doc/developer/options_internals.cpp callable_option
    **/
    //==================================================================================================================
    template<typename C> struct callable_option : private C
    {
      using element_type    = C;
      using type            = callable_option<C>;
      using identifier_type = callable_id;
      using label_type      = __::label_constant<kwk::str {"Callable"}>;

      // The single source of truth for the value type : no parallel generator_value_t chain exists.
      using value_type = std::remove_cvref_t<std::invoke_result_t<C&, kwk::config::position_type>>;

      constexpr callable_option() = default;

      constexpr callable_option(C c)
          : C(std::move(c))
      {
      }

      // ── settings-option protocol ──
      constexpr auto        operator()(identifier_type) const { return *this; }

      static constexpr auto label() { return label_type::value; }

      // By-value : `t->generator()` stays a value-yielding accessor (historical contract).
      constexpr auto        generator() const -> C { return static_cast<C const&>(*this); }

      template<typename CharT, typename Traits>
      friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                           callable_option const&) noexcept
      {
        return os << "Callable: " << kumi::typer<C>();
      }
    };
  }

  // Generator detection : the function-backed value terminal a collection packs.
  template<typename C> inline constexpr bool is_generator_v<__::callable_option<C>> = true;
  template<typename C> inline constexpr bool is_generator_v<__::offset_callable<C>> = true;

  //================================================================================================
  /**
    @ingroup settings
    @brief Callable setting for kwk::table and kwk::view

    `kwk::callable = f` maps a flat index to a value, computing reads on the fly (no allocation).

    ## Example:
    @include doc/generator.cpp
  **/
  //================================================================================================
  inline constexpr __::callable_id           callable {};
} // namespace kwk
