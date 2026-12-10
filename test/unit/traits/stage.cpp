//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

#include <array>

// The accessor options are namespace-scope constexpr, so decltype() carries a const that must be
// stripped before the role trait (specialized on the plain option wrapper) matches.
template<typename T> using stage_t = std::remove_cvref_t<T>;

//==================================================================================================
// The traversal role is claimed by affine and both curves (the curves also claim parametric).
//==================================================================================================
TTS_CASE("Stage traits : a traversal claims only the traversal and parametric roles")
{
  TTS_CONSTEXPR_EQUAL(kwk::is_traversal_v<stage_t<decltype(kwk::affine)>>, true);
  TTS_CONSTEXPR_EQUAL(kwk::is_parametric_v<stage_t<decltype(kwk::affine)>>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_traversal_v<stage_t<decltype(kwk::morton)>>, true);
  TTS_CONSTEXPR_EQUAL(kwk::is_parametric_v<stage_t<decltype(kwk::morton)>>, true);
  TTS_CONSTEXPR_EQUAL(kwk::is_traversal_v<stage_t<decltype(kwk::hilbert)>>, true);
  TTS_CONSTEXPR_EQUAL(kwk::is_parametric_v<stage_t<decltype(kwk::hilbert)>>, true);

  TTS_CONSTEXPR_EQUAL(kwk::is_boundary_v<stage_t<decltype(kwk::morton)>>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_finder_v<stage_t<decltype(kwk::hilbert)>>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_generator_v<stage_t<decltype(kwk::affine)>>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_continuous_v<stage_t<decltype(kwk::affine)>>, false);
};

//==================================================================================================
// The four quantizer options claim the continuous role directly, and each foreign role stays off
// for a sampled quantizer.
//==================================================================================================
TTS_CASE("Stage traits : a continuous quantizer claims only its role")
{
  TTS_CONSTEXPR_EQUAL(kwk::is_continuous_v<stage_t<decltype(kwk::floor)>>, true);
  TTS_CONSTEXPR_EQUAL(kwk::is_continuous_v<stage_t<decltype(kwk::ceil)>>, true);
  TTS_CONSTEXPR_EQUAL(kwk::is_continuous_v<stage_t<decltype(kwk::round)>>, true);
  TTS_CONSTEXPR_EQUAL(kwk::is_continuous_v<stage_t<decltype(kwk::nearest)>>, true);

  TTS_CONSTEXPR_EQUAL(kwk::is_traversal_v<stage_t<decltype(kwk::floor)>>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_boundary_v<stage_t<decltype(kwk::ceil)>>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_finder_v<stage_t<decltype(kwk::round)>>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_generator_v<stage_t<decltype(kwk::nearest)>>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_parametric_v<stage_t<decltype(kwk::floor)>>, false);
};

//==================================================================================================
// The boundary role splits into the restriction leaves (clamp, wrap, mirror) and the extension
// leaves (extend, halo) : `is_boundary_v` is exactly the union of the two.
//==================================================================================================
TTS_CASE("Stage traits : a boundary splits into restriction and extension leaves")
{
  TTS_CONSTEXPR_EQUAL(kwk::is_restriction_v<stage_t<decltype(kwk::clamp)>>, true);
  TTS_CONSTEXPR_EQUAL(kwk::is_restriction_v<stage_t<decltype(kwk::wrap)>>, true);
  TTS_CONSTEXPR_EQUAL(kwk::is_restriction_v<stage_t<decltype(kwk::mirror)>>, true);
  TTS_CONSTEXPR_EQUAL(kwk::is_extension_v<stage_t<decltype(kwk::clamp)>>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_extension_v<stage_t<decltype(kwk::wrap)>>, false);

  TTS_CONSTEXPR_EQUAL(kwk::is_extension_v<stage_t<decltype(kwk::extend<1>)>>, true);
  TTS_CONSTEXPR_EQUAL(kwk::is_extension_v<stage_t<decltype(kwk::extend<2>)>>, true);
  TTS_CONSTEXPR_EQUAL(kwk::is_restriction_v<stage_t<decltype(kwk::extend<1>)>>, false);

  constexpr auto periodic = [](auto i, auto) { return i; };
  TTS_CONSTEXPR_EQUAL(kwk::is_extension_v<stage_t<decltype(kwk::halo(periodic))>>, true);

  // The union catches both leaves and only the leaves.
  TTS_CONSTEXPR_EQUAL(kwk::is_boundary_v<stage_t<decltype(kwk::clamp)>>, true);
  TTS_CONSTEXPR_EQUAL(kwk::is_boundary_v<stage_t<decltype(kwk::extend<2>)>>, true);
  TTS_CONSTEXPR_EQUAL(kwk::is_boundary_v<stage_t<decltype(kwk::halo(periodic))>>, true);
  TTS_CONSTEXPR_EQUAL(kwk::is_traversal_v<stage_t<decltype(kwk::clamp)>>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_continuous_v<stage_t<decltype(kwk::mirror)>>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_finder_v<stage_t<decltype(kwk::extend<1>)>>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_generator_v<stage_t<decltype(kwk::wrap)>>, false);
};

//==================================================================================================
// The finder (associative lookup) and generator (callable terminal) roles are claimed by their
// option carriers, and by nothing else.
//==================================================================================================
TTS_CASE("Stage traits : finders and generators are detected by their option carriers")
{
  std::array<int, 3> keys = {0, 2, 5};
  using finder_t          = stage_t<decltype(kwk::associative(keys, 0))>;
  TTS_CONSTEXPR_EQUAL(kwk::is_finder_v<finder_t>, true);
  TTS_CONSTEXPR_EQUAL(kwk::is_traversal_v<finder_t>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_boundary_v<finder_t>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_generator_v<finder_t>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_parametric_v<finder_t>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_continuous_v<finder_t>, false);

  constexpr auto flat = [](auto n) { return static_cast<int>(n); };
  using generator_t   = stage_t<decltype(kwk::callable = flat)>;
  TTS_CONSTEXPR_EQUAL(kwk::is_generator_v<generator_t>, true);
  TTS_CONSTEXPR_EQUAL(kwk::is_finder_v<generator_t>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_traversal_v<generator_t>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_boundary_v<generator_t>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_continuous_v<generator_t>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_parametric_v<generator_t>, false);
};

//==================================================================================================
// Every role trait defaults to false, so an unrelated type claims nothing : the classification is
// total (an opt-in is required for a stage to be seen at all).
//==================================================================================================
TTS_CASE("Stage traits : unrelated types claim no role (the defaults are total)")
{
  TTS_CONSTEXPR_EQUAL(kwk::is_traversal_v<int>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_continuous_v<double>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_restriction_v<void>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_extension_v<void*>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_boundary_v<int>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_parametric_v<float>, false);
  TTS_CONSTEXPR_EQUAL((kwk::is_finder_v<kwk::shape<2, 3>>), false);
  TTS_CONSTEXPR_EQUAL(kwk::is_generator_v<std::nullptr_t>, false);
};
