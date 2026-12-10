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
    // Function-backed source : no `source_pointer` (owns no memory) ; `shape_of` reports one
    // dynamic dimension.
    template<typename C> constexpr auto shape_of(callable_option<C> const&)
    {
      return kwk::__::shape_t {kwk::_};
    }
  }
}
