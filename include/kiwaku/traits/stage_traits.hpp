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
    // The boundary option identifier attribute, forward declared so the specialization of the
    // restriction / extension opt-ins can name it. It is fully defined by settings/accessor.hpp.
    struct boundary_id;

    // The accessor option identifier, forward declared so the pipeline's self-property base can
    // name it. It is fully defined by settings/accessor.hpp.
    struct accessor_id;

    // Option wrappers, forward declared so the opt-in specializations in the stage headers can
    // be written against a known template. They are fully defined by their own headers.
    template<typename T> struct boundary_option;
    template<typename T> struct associative_option;

  } // namespace __

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Role trait : checks if a type is a traversal (sink) stage

    A traversal stage (`kwk::affine`, later `kwk::morton` / `kwk::hilbert`) turns a coordinate
    into a flat storage offset. It is mandatory, sits last and stays unique in a pipeline. The
    specialized variable template is false by default; each traversal opts in by specializing it
    on its stage type.

    @tparam T Type to analyze.
  **/
  //====================================================================================================================
  template<typename T> inline constexpr bool is_traversal_v   = false;

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Role trait : checks if a type is a coordinate adapter stage

    An adapter (`kwk::shifted_base`, later stretch/flip/...) maps a coordinate onto a transformed
    coordinate before the restriction / continuous / traversal sees it. False by default; each
    adapter opts in by specializing it on its stage type.

    @tparam T Type to analyze.
  **/
  //====================================================================================================================
  template<typename T> inline constexpr bool is_adapter_v     = false;

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Role trait : checks if a type is a continuous (real-coordinate) stage

    A continuous stage (`kwk::floor` / `kwk::ceil` / `kwk::round` / `kwk::nearest`, or a
    `kwk::__::continuous_t` carrier around a user callable) admits real (fractional) coordinates
    at the front of the chain and quantizes them back onto the lattice. It must sit first in the
    chain. False by default; the quantizer stages and the carrier opt in.

    @tparam T Type to analyze.
  **/
  //====================================================================================================================
  template<typename T> inline constexpr bool is_continuous_v  = false;

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Role trait : checks if a type is a restriction boundary stage

    A restriction stage (`kwk::clamp`, `kwk::wrap`, `kwk::mirror`) constrains a position into the
    valid index range of a dimension. The restrictive value-fill boundaries (deferred to the
    value-boundaries phase) sit with the restrictions in the family table, but they wrap the
    pipeline instead of sitting in it, so they do not claim this role. The specialized variable
    template is false by default; each rule opts in via its leaf strategy and the public spec on
    `kwk::__::boundary_option<T>`.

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

    An extension stage (`kwk::extend<N>`, `kwk::halo`) widens the accepted index interval of a
    dimension beyond the base extent. The extending value-fill boundary (deferred to the
    value-boundaries phase) sits with the extensions in the family table, but it wraps the
    pipeline instead of sitting in it, so it does not claim this role. False by default; each
    rule opts in via its leaf strategy and the public spec on `kwk::__::boundary_option<T>`.

    @tparam T Type to analyze.
  **/
  //====================================================================================================================
  template<typename T> inline constexpr bool is_extension_v   = false;

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Role trait : checks if a type is any kind of boundary stage

    The union of the restriction and extension roles — the two ways a stage can constrain a
    position. The pipeline's `domain()` walks back from the traversal over the boundary-only
    stages to report the innermost window.

    @tparam T Type to analyze.
  **/
  //====================================================================================================================
  template<typename T>
  inline constexpr bool is_boundary_v = is_restriction_v<T> || is_extension_v<T>;

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Role trait : checks if a type is a parametric stage

    A parametric stage (`kwk::morton` / `kwk::hilbert`) is a traversal that reads the shape the
    pipeline threads through — never the stride — and flattens the position through its
    space-filling curve. False by default; the parametric traversals opt in.

    @tparam T Type to analyze.
  **/
  //====================================================================================================================
  template<typename T> inline constexpr bool is_parametric_v = false;

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Role trait : checks if a type is a finder stage

    A finder stage (`kwk::associative`) resolves a key to an index. False by default; each
    associative option opts in by partial specialization on its wrapper.

    @tparam T Type to analyze.
  **/
  //====================================================================================================================
  template<typename T> inline constexpr bool is_finder_v     = false;

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Role trait : checks if a type is a generator stage

    A function-backed value terminal produces a value on the fly from an index instead of
    reading storage. False by default; the callable option (from `kwk::callable = f` / the
    `kwk::generator` factory) opts in by specializing it on `kwk::__::callable_option`, and a
    sliced sub-view's `kwk::__::offset_callable` re-wrap opts in alongside it.

    @tparam T Type to analyze.
  **/
  //====================================================================================================================
  template<typename T> inline constexpr bool is_generator_v  = false;

} // namespace kwk
