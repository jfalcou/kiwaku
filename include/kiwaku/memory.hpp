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
  //! @brief Traits selecting the backend of a blob and describing the elements a collection writes
  //!
  //! The [storage](@ref kwk_dev_storage) of a collection is a blob, whose template argument selects
  //! a backend. `as_storage_t` is that backend, and two traits tell whether a blob owns its region
  //! and whether the region is inside the object. The remaining traits describe the elements that
  //! `kwk::copy` and `kwk::fill` write: whether the collection accepts the assignment, and whether
  //! the assignment is `noexcept`.
  //====================================================================================================================
}

#include <kiwaku/detail/detail.hpp>
#include <kiwaku/memory/allocators.hpp>
#include <kiwaku/utility/topology.hpp>
#include <kiwaku/memory/algorithms.hpp>
#include <kiwaku/memory/blob.hpp>
