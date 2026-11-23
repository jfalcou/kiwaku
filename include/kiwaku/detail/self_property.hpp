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

namespace kwk::__
{
  //====================================================================================================================
  // self_property<Derived, Id, Element> : the "field over itself" option backbone.
  //
  // Several kwk options are their own value (bundle, shape, stride, layout, blob, accessor,
  // storage order, ...). Each repeats the same protocol : the self-describing type aliases, a
  // `label()` derived from its identifier's `to_str`, and an `operator()(identifier)` that
  // re-identifies the option through its own name. That whole block is factored here, so an option
  // only has to inherit `self_property<Self, MyId>`.
  //
  // `Element` is the option's `element_type`; it defaults to the option itself, and only differs
  // when an option names a distinct value element (e.g. `blob` whose element type is its storage
  // intent).
  //====================================================================================================================
  // The `label_type`/`element_type`/etc. aliases and the identity `operator()(identifier)` make an
  // option usable as its own value inside a properties pack; the per-class `<name>()` accessor
  // (that returns the option's own sub-object) lives on each option because it must cast down
  // through the enclosing object's *private* bases, which only that option's own members may do.
  template<typename Derived, typename Id, typename Element = Derived> struct self_property
  {
    using element_type    = Element;
    using type            = Derived;
    using identifier_type = Id;
    using label_type      = kumi::str;

    static constexpr label_type              label() { return to_str(Id {}); }

    template<typename Self> constexpr auto&& operator()(this Self&& self, Id const&) noexcept
    {
      using self_t = __::copy_cvref_t<Self, Derived>;
      return std::forward_like<Self>(static_cast<self_t&>(self));
    }
  };
}
