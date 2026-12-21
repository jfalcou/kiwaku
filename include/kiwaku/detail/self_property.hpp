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
    @brief Base class of a class whose objects are options by themselves

    An object of a class derived from this base is passed to a factory as is, whereas other options
    are passed as `identifier = value`. The base defines these members:
      - the aliases `element_type`, `type`, `identifier_type`, and `label_type`.
      - the static function `label()`, which returns `to_str(Id {})`.
      - an `operator()` that takes the identifier and returns the object as a `Derived`.

    With these members the class models `kumi::concepts::field`. The bag constructor constrains
    each of its options to model this concept.

    `shape_t` and other component classes of a collection derive from this base, so a shape is also
    an option. `blob_t` has this base as a private base class, so a blob does not model
    `kumi::concepts::field` and is not an option.

    @tparam Derived the class that derives from the base class.
    @tparam Id the identifier class of the option.
    @tparam Element the alias `element_type`, `Derived` by default.

    ## Example:
    @snippet{trimleft} doc/developer/options_internals.cpp self_property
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
