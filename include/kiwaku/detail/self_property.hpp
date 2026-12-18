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
  // The per-class `<name>()` accessor lives on each option : it casts down through the enclosing
  // *private* bases.
  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief The base class of a value that is its own option

    An object of a class that derives from it is given to a factory without an identifier. The
    base class defines the aliases `element_type`, `type`, `identifier_type`, and `label_type`,
    the static function `label()`, which returns `to_str(Id {})`, and an `operator()` that takes
    the identifier and returns the object as a `Derived`.

    @tparam Derived the class that derives from the base class.
    @tparam Id the class of the identifier of the option.
    @tparam Element the alias `element_type`, `Derived` by default.
  **/
  //====================================================================================================================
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
