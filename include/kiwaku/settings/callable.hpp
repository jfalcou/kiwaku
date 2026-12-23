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
#include <kiwaku/detail/type_traits.hpp>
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
      @brief Stores a generator's callable as a private base when its class is empty and not
             `final`, and as a `mutable` data member otherwise

      @tparam C the callable's type.

      ## Example:
      @snippet{trimleft} doc/developer/options_internals.cpp callable_storage
    **/
    //==================================================================================================================
    template<typename C> struct callable_storage
    {
      constexpr callable_storage() = default;

      constexpr explicit callable_storage(C c)
          : callable_(std::move(c))
      {
      }

      constexpr C&                       callable() const noexcept { return callable_; }

      KIWAKU_NO_UNIQUE_ADDRESS mutable C callable_;
    };

    template<typename C>
      requires(std::is_empty_v<C> && !std::is_final_v<C>)
    struct callable_storage<C> : private C
    {
      constexpr callable_storage() = default;

      constexpr explicit callable_storage(C c)
          : C(std::move(c))
      {
      }

      constexpr C& callable() const noexcept
      {
        return const_cast<C&>(static_cast<C const&>(*this));
      }
    };

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief The callable of a view that starts at an offset in a collection with a generator

      The call adds the offset to its index and calls the wrapped callable with the sum: such a
      view has no pointer to move to its first element. The builder wraps a function-backed
      source's callable in it when the bag contains `kwk::offset`, and the class keeps a copy of
      that callable in a `kwk::__::callable_storage`. A slice and a partial index of a generator
      add that option, and the view they return keeps its own copy of the callable.

      @tparam C the type of the wrapped callable, called with a `kwk::config::position_type`.

      ## Example:
      @snippet{trimleft} doc/developer/options_internals.cpp offset_callable
    **/
    //==================================================================================================================
    template<typename C> struct offset_callable : private callable_storage<C>
    {
      using value_type = std::remove_cvref_t<std::invoke_result_t<C&, kwk::config::position_type>>;

      constexpr offset_callable(C c, kwk::config::position_type off)
          : callable_storage<C>(std::move(c))
          , offset_(off)
      {
      }

      template<std::integral Index>
      constexpr value_type operator()(Index index) const
          noexcept(noexcept(std::declval<C&>()(std::declval<kwk::config::position_type>())))
      {
        return this->callable()(static_cast<kwk::config::position_type>(index) + offset_);
      }

      kwk::config::position_type offset_;
    };

    template<typename C> struct callable_option;

    struct callable_id : kumi::identifier<callable_id>
    {
      template<typename C> constexpr auto operator=(C const& c) const noexcept
      {
        return callable_option<std::decay_t<C>> {c};
      }

      friend constexpr auto to_str(callable_id) { return kwk::str {"Callable"}; }
    };

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief The `kwk::callable` option, and the component that computes a generator's elements

      The option stores its callable in a `kwk::__::callable_storage`, so the option accepts a
      function pointer, a `final` class, and a `mutable` lambda. The member `generator()` returns
      a reference to it, and a call through that reference keeps the callable's state from one
      read to the next. `value_type` is the type that the callable returns for a
      `kwk::config::position_type`, without its reference and its qualifiers. `kwk::callable = f`
      returns the option, which stores a copy of `f`, or a pointer to `f` when `f` is a function.

      The builder stores the option in a function-backed collection's pack, and takes the option's
      `value_type` as the collection's kind when the bag has no `kwk::kind`. Reading an element of
      that collection calls the result of `generator()` with the element's slot.

      @tparam C the callable's type.

      ## Example:
      @snippet{trimleft} doc/developer/options_internals.cpp callable_option
    **/
    //==================================================================================================================
    template<typename C> struct callable_option : private callable_storage<C>
    {
      using element_type    = C;
      using type            = callable_option<C>;
      using identifier_type = callable_id;
      using label_type      = __::label_constant<kwk::str {"Callable"}>;

      using value_type = std::remove_cvref_t<std::invoke_result_t<C&, kwk::config::position_type>>;

      constexpr callable_option() = default;

      constexpr callable_option(C c)
          : callable_storage<C>(std::move(c))
      {
      }

      template<typename Self>
      constexpr auto&& operator()(this Self&& self, identifier_type const&) noexcept
      {
        using option_t = __::copy_cvref_t<Self, callable_option>;
        return kwk::__::forward_like<Self>(static_cast<option_t&>(self));
      }

      static constexpr auto label() { return label_type::value; }

      constexpr C&          generator() const noexcept { return this->callable(); }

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
