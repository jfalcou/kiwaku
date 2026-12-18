//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/detail/abi.hpp>
#include <kiwaku/detail/type_traits.hpp>

namespace kwk::__
{
  // A flag : identifier + boolean value for a kumi::record option.
  template<kumi::str Name, typename T> struct flag : kumi::identifier<T>
  {
    using type            = T;
    using identifier_type = T;

    template<typename Self> constexpr bool operator()(this Self&&, identifier_type) { return true; }

    static constexpr auto                  name() { return Name; }
  };

  //! @ingroup kiwaku_developer_builder
  //! @brief The base class of an option that is a flag, stored as the bit `ID` of the flags of a
  //!        bag
  template<kumi::str Name, typename T, int ID> struct enumerated : flag<Name, T>
  {
    static constexpr int enumerated_value = ID;
  };

  template<typename T> inline constexpr bool is_enumerated_v = requires { T::enumerated_value; };

  template<typename T> using is_enumerated = std::bool_constant<is_enumerated_v<T>>;

  template<kumi::concepts::field O>
  inline constexpr int as_flags = []()
  {
    if constexpr(is_enumerated_v<O>) return (1 << O::type::enumerated_value);
    else return 0;
  }();

  // The kumi::record of the non-enumerated fields only.
  template<kumi::concepts::field... Os> constexpr auto as_values(Os&&... os)
  {
    return kumi::filter_not<is_enumerated>(kumi::record {KIWAKU_FWD(os)...});
  }

  template<typename T> struct maybe_binder_t
  {
    T value;
  };

  template<> struct maybe_binder_t<void>
  {
  };

  // element_type : the held value's own when it is an option face, void otherwise.
  template<bool HasValue, typename T> struct maybe_properties
  {
    using element_type = void;
  };
  template<typename T>
    requires requires { typename std::remove_cvref_t<T>::element_type; }
  struct maybe_properties<true, T>
  {
    using element_type = typename std::remove_cvref_t<T>::element_type;
  };

  template<typename T> struct maybe;

  // Detection of the `maybe` monad (the `or_else` fallback lift keys on it).
  template<typename T> struct is_maybe : std::false_type
  {
  };
  template<typename U> struct is_maybe<maybe<U>> : std::true_type
  {
  };
  template<typename T> inline constexpr bool is_maybe_v = is_maybe<T>::value;

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief The result of the lookup of an option in a bag, a value or nothing

    `maybe<T>` stores the value of the option in its member `value`, whereas `maybe<void>` is
    empty and stands for an absent option. The static member `has_value` distinguishes the two
    cases at compile time, so that each member function instantiates the code of its own case:
      - `value_or(u)` returns `value` when the option is present, and `u` otherwise.
      - `or_else(f, args...)` returns a `maybe` around `value` when the option is present.
        Otherwise it returns the result of `f(args...)`, wrapped in a `maybe` unless that result
        already is a `maybe`.
      - `transform(f)` returns a `maybe` around `f(value)` when the option is present, and a
        `maybe<void>` otherwise.
      - `as_tuple()` returns a tuple that contains `value` when the option is present, and an
        empty tuple otherwise.

    @tparam T the type of the value, `void` without a value.
  **/
  //====================================================================================================================
  template<typename T>
  struct KIWAKU_STRUCT_ABI maybe
      : maybe_binder_t<T>
      , maybe_properties<!std::is_void_v<T>, T>
  {
    static constexpr auto                                        has_value = !std::is_void_v<T>;

    template<typename Self, typename U> constexpr decltype(auto) value_or(this Self&& self, U&& u)
    {
      if constexpr(has_value) return kwk::__::forward_like<Self>(self.value);
      else return KIWAKU_FWD(u);
    }

    // Lazy bound fallback : re-lift the value when present, else call f and lift/return as-is ;
    // only the taken branch is instantiated.
    template<typename Self, typename F, typename... Args>
    constexpr auto or_else(this Self&& self, F&& f, Args&&... args)
    {
      if constexpr(has_value) return maybe<T> {kwk::__::forward_like<Self>(self.value)};
      else
      {
        using R_t = std::remove_cvref_t<decltype(KIWAKU_FWD(f)(KIWAKU_FWD(args)...))>;
        // Lift from the prvalue : a move-only fallback would not survive a copy through a named
        // local.
        if constexpr(is_maybe_v<R_t>) return KIWAKU_FWD(f)(KIWAKU_FWD(args)...);
        else return maybe<R_t> {KIWAKU_FWD(f)(KIWAKU_FWD(args)...)};
      }
    }

    // Map : apply f, lift the raw result back into a maybe ; absent stays maybe<void>.
    template<typename Self, typename F> constexpr auto transform(this Self&& self, F&& f)
    {
      if constexpr(has_value)
        return kwk::__::maybe {KIWAKU_FWD(f)(kwk::__::forward_like<Self>(self.value))};
      else return kwk::__::maybe<void> {};
    }

    // Presence filter : present → 1-element tuple, absent → empty (folds with kumi::cat).
    template<typename Self> constexpr auto as_tuple(this Self&& self)
    {
      if constexpr(has_value) return kumi::tuple {kwk::__::forward_like<Self>(self.value)};
      else return kumi::tuple<> {};
    }

    explicit constexpr operator bool() noexcept { return has_value; }

    // Hidden non-template friend : a constrained template friend would self-reference ;
    // `comparable_t` keeps `maybe<void>` well-formed.
    using comparable_t = __::conditional_t<has_value, std::remove_reference_t<T>, int>;
    friend constexpr bool operator==(maybe const& self, comparable_t const& other)
      requires has_value
    {
      return self.value == other;
    }
    friend constexpr bool operator!=(maybe const& self, comparable_t const& other)
      requires has_value
    {
      return !(self.value == other);
    }
  };

  template<typename T> maybe(T&& t) -> maybe<T>;
}
