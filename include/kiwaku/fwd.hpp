//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

namespace kwk
{
  /*
    Forward declaration of the concrete container-view object.

    `collection` is the concrete output type produced by the builder and every sub-view. It is a
    variadic template over its component property types (storage, layout, topology, axes,
    accessor, kind — a function-backed space swaps the storage slot for the callable option) in
    the exact argument order of its constructor, deduced by CTAD, where `Layout` couples the
    shape and stride into a single option. It is forward-declared here — and only here — so that
    traits and the builder can reference the (incomplete) type without pulling in the full
    definition and creating an include cycle.
  */
  template<typename... Opts> struct collection;

  namespace __
  {
    // The function object that assembles a `kwk::collection` from a bag of user options.
    struct builder_t;
  }

  /*
    The single construction authority instance. It is defined in `container/builder.hpp`; it is
    declared here — and only here — so the collection's sub-view and field-view factories
    (defined in `collection.hpp`) can call `kwk::builder` to rebuild a space from an option bag
    without including `container/builder.hpp`, which would form an include cycle through
    `collection.hpp`.
  */
  extern __::builder_t const builder;
}
