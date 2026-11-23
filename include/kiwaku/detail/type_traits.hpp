//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

namespace kwk
{
  namespace __
  {
    // LAZY conditional, unlike `std::conditional_t` (which must name BOTH branches as template
    // arguments of the instantiated `conditional`), a branch that is ill-formed for a given
    // instantiation is simply not produced. Use this in place of `std::conditional_t` whenever a
    // branch may not be nameable for every instantiation.
    template<bool> struct conditional
    {
      template<typename T, typename> using type = T;
    };

    template<> struct conditional<false>
    {
      template<typename, typename U> using type = U;
    };

    template<bool test, typename T, typename U>
    using conditional_t = conditional<test>::template type<T, U>;
  }

  namespace __
  {
    struct id
    {
      template<typename T> using type = T;
    };

    struct id_c
    {
      template<typename T> using type = T const;
    };

    struct id_ref
    {
      template<typename T> using type = T&;
    };

    struct id_cref
    {
      template<typename T> using type = T const&;
    };

    struct id_rref
    {
      template<typename T> using type = T&&;
    };

    struct id_crref
    {
      template<typename T> using type = T const&&;
    };

    template<typename> extern id         copy_cvref;

    template<typename T> extern id_c     copy_cvref<T const>;

    template<typename T> extern id_ref   copy_cvref<T&>;

    template<typename T> extern id_rref  copy_cvref<T&&>;

    template<typename T> extern id_cref  copy_cvref<T const&>;

    template<typename T> extern id_crref copy_cvref<T const&&>;

    template<typename From, typename To>
    using copy_cvref_t = typename decltype(copy_cvref<From>)::template type<To>;
  }

}
