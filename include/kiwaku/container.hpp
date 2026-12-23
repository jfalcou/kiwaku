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
  //! @defgroup container Containers
  //! @brief KIWAKU containers
  //!
  //! Container classes and helpers : traits, builder, collection, generator, view, table.
  //!
  //! @defgroup kiwaku_developer_builder Builder
  //! @brief Functions and classes that build a collection from its options
  //!
  //! The [builder](@ref kwk_dev_builder) merges the options of a call into a bag, checks them, and
  //! computes each component of the [collection](@ref kwk_dev_collection) from that bag. Most
  //! functions compute a component or check a combination of options. The others construct and
  //! destroy the elements of a table. The classes and the traits are:
  //! - the class `builder_t` of `kwk::builder`.
  //! - the bag, its options and their base classes, and the `maybe` that a lookup returns.
  //! - the sources, their options, and the view returned by slicing a temporary table.
  //! - the traits that select a collection's special members, and the constructor tag `populate_t`.
  //! - the traits and the concept that the builder tests on a bag or on a collection.
  //====================================================================================================================
}

#include <kiwaku/detail/detail.hpp>
#include <kiwaku/container/traits.hpp>
#include <kiwaku/container/builder.hpp>
#include <kiwaku/container/cells.hpp>
#include <kiwaku/container/collection.hpp>
#include <kiwaku/container/generator.hpp>
#include <kiwaku/container/view.hpp>
#include <kiwaku/container/table.hpp>
