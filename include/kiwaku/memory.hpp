//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

namespace kwk
{
  //====================================================================================================================
  //! @defgroup memory Memory Utilities
  //! @brief Memory management utilities
  //!
  //! Allocators, `kwk::blob`, and the cell algorithms `kwk::copy` and `kwk::fill`.
  //!
  //! ## Example:
  //! @include doc/memory.cpp
  //====================================================================================================================

  //====================================================================================================================
  //! @defgroup kiwaku_developer_storage Storage
  //! @brief Classes and traits of collection storage and of the memory algorithms
  //!
  //! The [storage](@ref kwk_dev_storage) of a collection is a blob, whose template argument selects
  //! a backend. `as_storage_t` is that backend. Three traits test these properties:
  //!
  //! - whether a blob owns its region.
  //! - whether a backend stores its region inside the object.
  //! - whether a blob stores its region inside the object.
  //!
  //! The other traits describe the collection that `kwk::copy` and `kwk::fill` write into: whether
  //! it accepts the assignment, and whether the assignment is `noexcept`.
  //====================================================================================================================
}

#include <kiwaku/detail/detail.hpp>
#include <kiwaku/memory/allocators.hpp>
#include <kiwaku/utility/topology.hpp>
#include <kiwaku/memory/algorithms.hpp>
#include <kiwaku/memory/blob.hpp>
#include <kiwaku/memory/utils.hpp>
