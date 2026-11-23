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
  //! This module defines the allocators (`kwk::heap`, `kwk::stack<N>`), the opaque
  //! `kwk::any_allocator`, the raw storage backend `kwk::blob`, and the memory algorithms that
  //! populate and manage collection cells (`kwk::copy`, `kwk::fill`, `kwk::initialize`,
  //! `kwk::destroy`). Function-backed (generator) spaces own no memory and live outside this
  //! module.
  //!
  //! ## Example:
  //! @include doc/memory.cpp
  //====================================================================================================================
}

#include <kiwaku/detail/detail.hpp>
#include <kiwaku/memory/utils.hpp>
#include <kiwaku/memory/allocators.hpp>
#include <kiwaku/utility/topology.hpp>
#include <kiwaku/memory/algorithms.hpp>
#include <kiwaku/memory/blob.hpp>
