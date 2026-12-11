//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <cstddef>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <bit>
#include <type_traits>
#include <concepts>
#include <new>

#include <kumi/kumi.hpp>

namespace kwk
{
  //==================================================================================================================
  // The kumi product protocol : shapes, strides, records, fibers and bundles are kumi products,
  // re-exported whole as a namespace alias (`kwk::kumi::get`, `kwk::kumi::concepts`, ...).
  //==================================================================================================================
  namespace kumi = ::kumi;

  // The compile-time string type (kumi's `str`) : the display vocabulary of the options' labels
  // and the axes' names.
  using kumi::str;
}

namespace kwk::__
{
  template<kumi::str Label>
  using label_constant = std::integral_constant<std::remove_cv_t<decltype(Label)>, Label>;
}
