//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/detail/detail.hpp>

namespace kwk
{
  namespace __
  {
    // Forward-declared so the restriction / extension opt-ins can name it ; defined by
    // settings/accessor.hpp.
    struct boundary_id;

    // Forward-declared so the pipeline's self-property base can name it ; defined by
    // settings/accessor.hpp.
    struct accessor_id;

    // Option wrappers, forward-declared so the stage opt-in specializations can be written against
    // a known template ; defined by their own headers.
    template<typename T> struct boundary_option;
    template<typename T> struct associative_option;

  } // namespace __

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Role trait : checks if a type is a traversal (sink) stage

    Turns a coordinate into a flat storage offset. Mandatory, last, unique in the pipeline.

    @tparam T Type to analyze.
  **/
  //====================================================================================================================
  template<typename T> inline constexpr bool is_traversal_v   = false;

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Role trait : checks if a type is a continuous (real-coordinate) stage

    Admits fractional coordinates at the front of the chain and quantizes them back onto the
  lattice.

    @tparam T Type to analyze.
  **/
  //====================================================================================================================
  template<typename T> inline constexpr bool is_continuous_v  = false;

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Role trait : checks if a type is a restriction boundary stage

    Constrains a position into a dimension's valid index range.

    @tparam T Type to analyze.

    ## Example:
    @include doc/traits.cpp
  **/
  //====================================================================================================================
  template<typename T> inline constexpr bool is_restriction_v = false;

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Role trait : checks if a type is an extension boundary stage

    Widens the accepted index interval beyond the base extent.

    @tparam T Type to analyze.
  **/
  //====================================================================================================================
  template<typename T> inline constexpr bool is_extension_v   = false;

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Role trait : checks if a type is any kind of boundary stage

    The union of the restriction and extension roles.

    @tparam T Type to analyze.
  **/
  //====================================================================================================================
  template<typename T>
  inline constexpr bool is_boundary_v = is_restriction_v<T> || is_extension_v<T>;

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Role trait : checks if a type is a parametric stage

    A traversal reading the shape (never the stride) through a space-filling curve.

    @tparam T Type to analyze.
  **/
  //====================================================================================================================
  template<typename T> inline constexpr bool is_parametric_v = false;

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Role trait : checks if a type is a finder stage

    Resolves a key to an index.

    @tparam T Type to analyze.
  **/
  //====================================================================================================================
  template<typename T> inline constexpr bool is_finder_v     = false;

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Role trait : checks if a type is a generator stage

    A function-backed value terminal : produces a value on the fly from an index.

    @tparam T Type to analyze.
  **/
  //====================================================================================================================
  template<typename T> inline constexpr bool is_generator_v  = false;

} // namespace kwk
