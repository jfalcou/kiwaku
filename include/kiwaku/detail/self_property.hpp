//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/detail/dependencies.hpp>
#include <kiwaku/detail/type_traits.hpp>

namespace kwk::__
{
  //====================================================================================================================
  // self_property<Derived, Id, Element> : the "field over itself" backbone — aliases, `label()`
  // from `to_str`, identity `operator()(identifier)`.
  //====================================================================================================================
  // The per-class `<name>()` accessor lives on each option : it casts down through the enclosing
  // *private* bases.
  template<typename Derived, typename Id, typename Element = Derived> struct self_property
  {
    using element_type    = Element;
    using type            = Derived;
    using identifier_type = Id;

    static constexpr auto label() { return to_str(Id {}); }

    using label_type = std::integral_constant<kumi::str<label().size()>, label()>;

    template<typename Self> constexpr auto&& operator()(this Self&& self, Id const&) noexcept
    {
      using self_t = __::copy_cvref_t<Self, Derived>;
      return kwk::__::forward_like<Self>(static_cast<self_t&>(self));
    }
  };
}
