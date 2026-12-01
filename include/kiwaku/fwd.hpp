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
    @brief The concrete container-view type produced by the builder and every sub-view

    Variadic over its component property types (storage, layout, topology, axes, accessor,
    kind), in the exact order of its constructor, deduced by CTAD. Forward-declared here only
    so traits and the builder can use the incomplete type without an include cycle.
  */
  template<typename... Opts> struct collection;

  namespace __
  {
    // The function object that assembles a `kwk::collection` from a bag of user options.
    struct builder_t;
  }

  /*
    @brief The single construction authority instance

    Defined in `container/builder.hpp`, declared here so the collection's sub-view and
    field-view factories can call it without including that header (an include cycle).
  */
  extern __::builder_t const builder;
}
