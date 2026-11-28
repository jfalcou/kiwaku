//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/settings/callable.hpp>
#include <kiwaku/utility/layout/shape.hpp>

namespace kwk
{
  namespace __
  {
    // A function-backed source consumes indices and returns values on demand; it owns no memory
    // region, so `source_pointer` is deliberately not provided. `shape_of` reports a single
    // dynamic dimension (the builder sizes a function-backed space through its own options).
    //
    // The `callable_option<C>` class template itself lives in <kiwaku/settings/callable.hpp>
    // (it is the settings-level option produced by `kwk::callable = callable` / the
    // `kwk::generator` factory). This header only contributes the source-layer adapters that let
    // the builder recognize a function-backed source.
    template<typename C> constexpr auto shape_of(callable_option<C> const&)
    {
      return kwk::shape {kwk::_};
    }
  }
}
