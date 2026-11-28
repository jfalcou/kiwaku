//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

//==================================================================================================
// The boundary conditions as raw accessor stages and as standalone (position, shape) -> position
// functors. Each boundary is a callable `operator()(pos, shape)` (mapping component-wise over the
// position) that also exposes the boundary-conditions protocol.
//
//   clamp  : project every index into [0, extent).
//   wrap   : fold every index onto [0, extent) periodically.
//   mirror : reflect every index inside [0, extent).
//   extend<N> : admit a ghost halo of width N on each side, N == 0 degenerates to clamp.
//   halo(rule) : caller-defined haloing (the escape hatch for an arbitrary boundary).
//
// Degenerate extents (size-0 / size-1) must never hit modulo-by-zero and must fold every index
// onto the (single, if any) valid element.
//==================================================================================================

TTS_CASE("Boundaries : degenerate size-0 dimensions never divide by zero")
{
  // clamp on an empty extent : clamp to [0, 0-1] maps to -1 (no storage to read here, we assert
  // the *mapping* directly so there is no UB).
  float clamp_guard =
      static_cast<float>(kumi::get<0>(kwk::__::clamp_t {}(kumi::tuple {3.0}, kwk::shape {0})));
  TTS_EQUAL(clamp_guard, -1.0);

  // wrap on an empty extent : nothing to fold onto -> 0 (avoiding the modulo-by-zero).
  float wrap_guard =
      static_cast<float>(kumi::get<0>(kwk::__::wrap_t {}(kumi::tuple {3.0}, kwk::shape {0})));
  TTS_EQUAL(wrap_guard, 0.0);

  // mirror on an empty extent : the period is 2*(size-1); the sp<=1 guard prevents the div-by-zero.
  float mirror_guard =
      static_cast<float>(kumi::get<0>(kwk::__::mirror_t {}(kumi::tuple {-2.0}, kwk::shape {0})));
  TTS_EQUAL(mirror_guard, 0.0);
};

TTS_CASE("Boundaries : size-1 dimensions fold every index onto the single element")
{
  // Every signed index projects to index 0 (the only element) for each built-in.
  TTS_EQUAL(kumi::get<0>(kwk::__::clamp_t {}(kumi::tuple {3}, kwk::shape {1_c})),
            std::ptrdiff_t {0});
  TTS_EQUAL(kumi::get<0>(kwk::__::clamp_t {}(kumi::tuple {-1}, kwk::shape {1_c})),
            std::ptrdiff_t {0});
  TTS_EQUAL(kumi::get<0>(kwk::__::wrap_t {}(kumi::tuple {2}, kwk::shape {1_c})),
            std::ptrdiff_t {0});
  TTS_EQUAL(kumi::get<0>(kwk::__::wrap_t {}(kumi::tuple {-4}, kwk::shape {1_c})),
            std::ptrdiff_t {0});
  TTS_EQUAL(kumi::get<0>(kwk::__::mirror_t {}(kumi::tuple {3}, kwk::shape {1_c})),
            std::ptrdiff_t {0});
  TTS_EQUAL(kumi::get<0>(kwk::__::mirror_t {}(kumi::tuple {-1}, kwk::shape {1_c})),
            std::ptrdiff_t {0});
};

TTS_CASE("Boundaries : clamp / wrap / mirror map out-of-range indices")
{
  // clamp projects into [0, 3].
  TTS_EQUAL(kumi::get<0>(kwk::__::clamp_t {}(kumi::tuple {9}, kwk::shape {4_c})),
            std::ptrdiff_t {3});
  TTS_EQUAL(kumi::get<0>(kwk::__::clamp_t {}(kumi::tuple {-2}, kwk::shape {4_c})),
            std::ptrdiff_t {0});

  // wrap folds periodically into [0, 3].
  TTS_EQUAL(kumi::get<0>(kwk::__::wrap_t {}(kumi::tuple {4}, kwk::shape {4_c})),
            std::ptrdiff_t {0});
  TTS_EQUAL(kumi::get<0>(kwk::__::wrap_t {}(kumi::tuple {5}, kwk::shape {4_c})),
            std::ptrdiff_t {1});
  TTS_EQUAL(kumi::get<0>(kwk::__::wrap_t {}(kumi::tuple {-1}, kwk::shape {4_c})),
            std::ptrdiff_t {3});

  // mirror reflects : period = 2*(4-1) = 6.
  TTS_EQUAL(kumi::get<0>(kwk::__::mirror_t {}(kumi::tuple {4}, kwk::shape {4_c})),
            std::ptrdiff_t {2});
  TTS_EQUAL(kumi::get<0>(kwk::__::mirror_t {}(kumi::tuple {5}, kwk::shape {4_c})),
            std::ptrdiff_t {1});
  TTS_EQUAL(kumi::get<0>(kwk::__::mirror_t {}(kumi::tuple {-1}, kwk::shape {4_c})),
            std::ptrdiff_t {1});
  TTS_EQUAL(kumi::get<0>(kwk::__::mirror_t {}(kumi::tuple {-2}, kwk::shape {4_c})),
            std::ptrdiff_t {2});
};

TTS_CASE("Boundaries : extend(N) admits a ghost halo, N == 0 degenerates to clamp")
{
  kwk::shape sh {5_c};

  // The halo passes through unchanged; anything beyond the halo clamps onto the nearest hal cell.
  TTS_EQUAL(kumi::get<0>(kwk::extend_t<1> {}(kumi::tuple {-1}, sh)), std::ptrdiff_t {-1});
  TTS_EQUAL(kumi::get<0>(kwk::extend_t<1> {}(kumi::tuple {-2}, sh)), std::ptrdiff_t {-1});
  TTS_EQUAL(kumi::get<0>(kwk::extend_t<1> {}(kumi::tuple {5}, sh)), std::ptrdiff_t {5});
  TTS_EQUAL(kumi::get<0>(kwk::extend_t<1> {}(kumi::tuple {6}, sh)), std::ptrdiff_t {5});

  // N == 0 is precisely clamp : nothing is extended, out-of-range clamps onto the edge.
  TTS_EQUAL(kumi::get<0>(kwk::extend_t<0> {}(kumi::tuple {-1}, sh)), std::ptrdiff_t {0});
  TTS_EQUAL(kumi::get<0>(kwk::extend_t<0> {}(kumi::tuple {9}, sh)), std::ptrdiff_t {4});
};

TTS_CASE("Boundaries : halo(rule) applies a caller-defined haloing component-wise")
{
  // A caller-written halo rule : periodize (fold any integer index into [0, sp-1]).
  auto periodic = [](auto i, auto s)
  {
    auto sp = static_cast<std::ptrdiff_t>(s);
    auto ip = static_cast<std::ptrdiff_t>(i);
    if(sp == 0) return std::ptrdiff_t {0};
    auto r = ip % sp;
    return r < 0 ? r + sp : r;
  };

  kwk::shape sh {5_c};
  TTS_EQUAL(kumi::get<0>(kwk::__::halo_t<decltype(periodic)> {periodic}(kumi::tuple {5}, sh)),
            std::ptrdiff_t {0});
  TTS_EQUAL(kumi::get<0>(kwk::__::halo_t<decltype(periodic)> {periodic}(kumi::tuple {-3}, sh)),
            std::ptrdiff_t {2});

  // halo is recognized as an *extension* boundary stage, so it pipes/behaves exactly like the
  // built-ins, and the domain-widening rules (extend, halo) are never restrictions.
  TTS_EXPECT(kwk::is_extension_v<kwk::__::boundary_option<kwk::__::halo_t<decltype(periodic)>>>);
  TTS_EXPECT(kwk::is_extension_v<kwk::__::boundary_option<kwk::extend_t<1>>>);
  TTS_EXPECT(kwk::is_boundary_v<kwk::__::boundary_option<kwk::__::halo_t<decltype(periodic)>>>);
  TTS_EXPECT(!kwk::is_restriction_v<kwk::__::boundary_option<kwk::extend_t<1>>>);
};

//==================================================================================================
// The boundary-conditions protocol : every boundary option also exposes
// `static constexpr domain(extent) -> window` (the identity window { base, box } over which the
// condition maps every index to itself). `base` is the per-leaf origin, `box` a unit-strided
// layout.
//==================================================================================================

// A rule that *knows* its valid region (via a static constexpr member) must live at namespace
// scope (a local class may not declare template members).
struct widened_halo
{
  constexpr auto                            operator()(auto i, auto) const { return i; }
  template<auto... S> static constexpr auto domain(kwk::shape<S...> const& sh)
  {
    return kwk::__::identity_window(
        sh,
        [](auto) { return std::ptrdiff_t {2}; },
        [](auto e) { return static_cast<std::ptrdiff_t>(e); });
  }
};

TTS_CASE("Boundaries : domain(extent) reports the identity window for each built-in")
{
  using namespace kwk::literals;

  // Per-axis reads route through the shape/stride's own get<>.
  auto len = [](auto&& s, auto i) { return static_cast<std::ptrdiff_t>(get<i.value>(KWK_FWD(s))); };

  // clamp : identity over the whole base cell -> base 0, box shape 5, unit stride.
  {
    kwk::shape sh {5_c};
    auto       w = decltype(kwk::clamp)::domain(sh);
    TTS_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(w.base)), 0);
    TTS_EQUAL(len(w.box.shape(), kumi::index<0>), 5);
    TTS_EQUAL(w.box.shape().size(), std::size_t {5});
    TTS_EQUAL(len(w.box.stride(), kumi::index<0>), 1);
  }

  // wrap / mirror : same full base cell.
  {
    kwk::shape sh {4_c};
    TTS_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(decltype(kwk::wrap)::domain(sh).base)), 0);
    TTS_EQUAL(len(decltype(kwk::wrap)::domain(sh).box.shape(), kumi::index<0>), 4);
    TTS_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(decltype(kwk::mirror)::domain(sh).base)), 0);
    TTS_EQUAL(len(decltype(kwk::mirror)::domain(sh).box.shape(), kumi::index<0>), 4);
  }

  // extend<N> : the identity window is the halo, widened by 2N and shifted left by N. A const
  // member : the window is read off the rule *value*, so the call is an instance call.
  {
    kwk::shape sh {5_c};
    auto       w = kwk::extend<1>.domain(sh);
    TTS_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(w.base)), -1);
    TTS_EQUAL(len(w.box.shape(), kumi::index<0>), 7);
    TTS_EQUAL(w.box.shape().size(), std::size_t {7});
    TTS_EQUAL(len(w.box.stride(), kumi::index<0>), 1);
  }

  // extend<0> degenerates to clamp : base 0, box shape == extent.
  {
    kwk::shape sh {5_c};
    auto       w0 = kwk::extend<0>.domain(sh);
    TTS_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(w0.base)), 0);
    TTS_EQUAL(len(w0.box.shape(), kumi::index<0>), 5);
  }

  // Multi-dim : every axis gains its own origin and widened length.
  {
    kwk::shape sh {5_c, 3_c};
    auto       w = kwk::extend<1>.domain(sh);
    TTS_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(w.base)), -1);
    TTS_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<1>(w.base)), -1);
    TTS_EQUAL(len(w.box.shape(), kumi::index<0>), 7);
    TTS_EQUAL(len(w.box.shape(), kumi::index<1>), 5);
    TTS_EQUAL(w.box.shape().size(), std::size_t {35});
    TTS_EQUAL(len(w.box.stride(), kumi::index<0>), 1);
    TTS_EQUAL(len(w.box.stride(), kumi::index<1>), 1);
  }
};

TTS_CASE("Boundaries : halo(rule) defaults to the full extent unless the rule reports otherwise")
{
  using namespace kwk::literals;

  // Default : an ordinary lambda-backed rule knows nothing, so domain reports the full extent.
  auto periodic = [](auto i, auto s)
  {
    auto sp = static_cast<std::ptrdiff_t>(s);
    auto ip = static_cast<std::ptrdiff_t>(i);
    if(sp == 0) return std::ptrdiff_t {0};
    auto r = ip % sp;
    return r < 0 ? r + sp : r;
  };

  auto len = [](auto&& s, auto i) { return static_cast<std::ptrdiff_t>(get<i.value>(KWK_FWD(s))); };

  kwk::shape sh {5_c};
  {
    auto w = decltype(kwk::halo(periodic))::domain(sh);
    TTS_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(w.base)), 0);
    TTS_EQUAL(len(w.box.shape(), kumi::index<0>), 5);
  }

  // A rule that *knows* its domain region (via a static constexpr member) is honored.
  auto wg = decltype(kwk::halo(widened_halo {}))::domain(sh);
  TTS_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(wg.base)), 2);
  TTS_EQUAL(len(wg.box.shape(), kumi::index<0>), 5);
};

TTS_CASE("Boundaries : wrap folds multi-period offsets, per axis")
{
  // Multi-period : the fold is a true modulo, not a single subtraction.
  TTS_EQUAL(kumi::get<0>(kwk::__::wrap_t {}(kumi::tuple {13}, kwk::shape {5_c})),
            std::ptrdiff_t {3});
  TTS_EQUAL(kumi::get<0>(kwk::__::wrap_t {}(kumi::tuple {-13}, kwk::shape {5_c})),
            std::ptrdiff_t {2});
  TTS_EQUAL(kumi::get<0>(kwk::__::wrap_t {}(kumi::tuple {-13}, kwk::shape {4_c})),
            std::ptrdiff_t {3});

  // 2-D : each axis folds on its own extent (the axes are independent).
  TTS_EQUAL(kumi::get<0>(kwk::__::wrap_t {}(kumi::tuple {7, -6}, kwk::shape {4_c, 5_c})),
            std::ptrdiff_t {3});
  TTS_EQUAL(kumi::get<1>(kwk::__::wrap_t {}(kumi::tuple {7, -6}, kwk::shape {4_c, 5_c})),
            std::ptrdiff_t {4});
};

TTS_CASE("Boundaries : mirror reflects at the period edges, per axis")
{
  // E = 4 : period 2*(E-1) = 6 — the taps pin E, E+1, 2E-1, 2E and the negative side.
  TTS_EQUAL(kumi::get<0>(kwk::__::mirror_t {}(kumi::tuple {4}, kwk::shape {4_c})),
            std::ptrdiff_t {2});
  TTS_EQUAL(kumi::get<0>(kwk::__::mirror_t {}(kumi::tuple {5}, kwk::shape {4_c})),
            std::ptrdiff_t {1});
  TTS_EQUAL(kumi::get<0>(kwk::__::mirror_t {}(kumi::tuple {7}, kwk::shape {4_c})),
            std::ptrdiff_t {1});
  TTS_EQUAL(kumi::get<0>(kwk::__::mirror_t {}(kumi::tuple {8}, kwk::shape {4_c})),
            std::ptrdiff_t {2});
  TTS_EQUAL(kumi::get<0>(kwk::__::mirror_t {}(kumi::tuple {-1}, kwk::shape {4_c})),
            std::ptrdiff_t {1});
  TTS_EQUAL(kumi::get<0>(kwk::__::mirror_t {}(kumi::tuple {-4}, kwk::shape {4_c})),
            std::ptrdiff_t {2});
  TTS_EQUAL(kumi::get<0>(kwk::__::mirror_t {}(kumi::tuple {-6}, kwk::shape {4_c})),
            std::ptrdiff_t {0});

  // 2-D : each axis reflects on its own period.
  TTS_EQUAL(kumi::get<0>(kwk::__::mirror_t {}(kumi::tuple {5, -3}, kwk::shape {4_c, 5_c})),
            std::ptrdiff_t {1});
  TTS_EQUAL(kumi::get<1>(kwk::__::mirror_t {}(kumi::tuple {5, -3}, kwk::shape {4_c, 5_c})),
            std::ptrdiff_t {3});
};

TTS_CASE("Boundaries : extend<N> clamps both sides of the halo, per axis")
{
  kwk::shape sh {5_c};

  // N = 2 : the halo is [-2, 6]; beyond it, each side clamps onto its own halo edge.
  TTS_EQUAL(kumi::get<0>(kwk::extend_t<2> {}(kumi::tuple {-1}, sh)), std::ptrdiff_t {-1});
  TTS_EQUAL(kumi::get<0>(kwk::extend_t<2> {}(kumi::tuple {-2}, sh)), std::ptrdiff_t {-2});
  TTS_EQUAL(kumi::get<0>(kwk::extend_t<2> {}(kumi::tuple {-3}, sh)), std::ptrdiff_t {-2});
  TTS_EQUAL(kumi::get<0>(kwk::extend_t<2> {}(kumi::tuple {5}, sh)), std::ptrdiff_t {5});
  TTS_EQUAL(kumi::get<0>(kwk::extend_t<2> {}(kumi::tuple {6}, sh)), std::ptrdiff_t {6});
  TTS_EQUAL(kumi::get<0>(kwk::extend_t<2> {}(kumi::tuple {7}, sh)), std::ptrdiff_t {6});

  // 2-D : each axis extends and clamps on its own extent.
  TTS_EQUAL(kumi::get<0>(kwk::extend_t<2> {}(kumi::tuple {-1, 6}, kwk::shape {3_c, 4_c})),
            std::ptrdiff_t {-1});
  TTS_EQUAL(kumi::get<1>(kwk::extend_t<2> {}(kumi::tuple {-1, 6}, kwk::shape {3_c, 4_c})),
            std::ptrdiff_t {5});
  TTS_EQUAL(kumi::get<0>(kwk::extend_t<2> {}(kumi::tuple {4, -3}, kwk::shape {3_c, 4_c})),
            std::ptrdiff_t {4});
  TTS_EQUAL(kumi::get<1>(kwk::extend_t<2> {}(kumi::tuple {4, -3}, kwk::shape {3_c, 4_c})),
            std::ptrdiff_t {-2});
};

TTS_CASE("Boundaries : size-2 dimensions keep their two-element fold")
{
  // wrap on E = 2 : the period is the extent itself.
  TTS_EQUAL(kumi::get<0>(kwk::__::wrap_t {}(kumi::tuple {5}, kwk::shape {2_c})),
            std::ptrdiff_t {1});
  TTS_EQUAL(kumi::get<0>(kwk::__::wrap_t {}(kumi::tuple {-5}, kwk::shape {2_c})),
            std::ptrdiff_t {1});

  // mirror on E = 2 : the period is 2*(E-1) = 2 — the two cells alternate.
  TTS_EQUAL(kumi::get<0>(kwk::__::mirror_t {}(kumi::tuple {3}, kwk::shape {2_c})),
            std::ptrdiff_t {1});
  TTS_EQUAL(kumi::get<0>(kwk::__::mirror_t {}(kumi::tuple {4}, kwk::shape {2_c})),
            std::ptrdiff_t {0});
  TTS_EQUAL(kumi::get<0>(kwk::__::mirror_t {}(kumi::tuple {-1}, kwk::shape {2_c})),
            std::ptrdiff_t {1});

  // clamp and extend on E = 2.
  TTS_EQUAL(kumi::get<0>(kwk::__::clamp_t {}(kumi::tuple {5}, kwk::shape {2_c})),
            std::ptrdiff_t {1});
  TTS_EQUAL(kumi::get<0>(kwk::extend_t<1> {}(kumi::tuple {2}, kwk::shape {2_c})),
            std::ptrdiff_t {2});
  TTS_EQUAL(kumi::get<0>(kwk::extend_t<1> {}(kumi::tuple {-2}, kwk::shape {2_c})),
            std::ptrdiff_t {-1});
};

//==================================================================================================
// The per-dimension generalisation of extend : each ghost width may be static or dynamic, and
// one width per axis is matched one-for-one against the position's flat leaf count. A single
// width stays uniform (broadcast over every dimension), exactly as before.
//==================================================================================================

TTS_CASE("Boundaries : extend<2, 1> widens each axis by its own ghost count")
{
  // shape {3_c, 4_c}, ghosts {2, 1} : the halos are [-2, 4] on axis 0 and [-1, 4] on axis 1.
  TTS_EQUAL(kumi::get<0>(kwk::extend_t<2, 1> {}(kumi::tuple {-1, 0}, kwk::shape {3_c, 4_c})),
            std::ptrdiff_t {-1});
  TTS_EQUAL(kumi::get<1>(kwk::extend_t<2, 1> {}(kumi::tuple {-1, 0}, kwk::shape {3_c, 4_c})),
            std::ptrdiff_t {0});
  TTS_EQUAL(kumi::get<0>(kwk::extend_t<2, 1> {}(kumi::tuple {-3, 5}, kwk::shape {3_c, 4_c})),
            std::ptrdiff_t {-2});
  TTS_EQUAL(kumi::get<1>(kwk::extend_t<2, 1> {}(kumi::tuple {-3, 5}, kwk::shape {3_c, 4_c})),
            std::ptrdiff_t {4});
  TTS_EQUAL(kumi::get<0>(kwk::extend_t<2, 1> {}(kumi::tuple {4, -2}, kwk::shape {3_c, 4_c})),
            std::ptrdiff_t {4});
  TTS_EQUAL(kumi::get<1>(kwk::extend_t<2, 1> {}(kumi::tuple {4, -2}, kwk::shape {3_c, 4_c})),
            std::ptrdiff_t {-1});

  // The option spelling rides the pipeline : the per-axis widths are what the stage carries.
  TTS_EXPECT((kwk::is_extension_v<kwk::__::boundary_option<kwk::extend_t<2, 1>>>));
  TTS_EXPECT((!kwk::is_restriction_v<kwk::__::boundary_option<kwk::extend_t<2, 1>>>));
};

TTS_CASE("Boundaries : extend_t reads its ghost widths at runtime (dynamic and mixed)")
{
  // Fully dynamic : the widths are stored on the rule, read at every call.
  TTS_TYPE_IS(decltype(kwk::extend_t {2, 1}), (kwk::extend_t<kwk::_, kwk::_>));
  TTS_EQUAL(kumi::get<0>(kwk::extend_t {2, 1}(kumi::tuple {-3, 5}, kwk::shape {3_c, 4_c})),
            std::ptrdiff_t {-2});
  TTS_EQUAL(kumi::get<1>(kwk::extend_t {2, 1}(kumi::tuple {-3, 5}, kwk::shape {3_c, 4_c})),
            std::ptrdiff_t {4});

  // Mixed : the first width is static (absorbed, EBO'd), the second dynamic (stored).
  TTS_EQUAL(kumi::get<0>(kwk::extend_t {2_c, 1}(kumi::tuple {-3, 5}, kwk::shape {3_c, 4_c})),
            std::ptrdiff_t {-2});
  TTS_EQUAL(kumi::get<1>(kwk::extend_t {2_c, 1}(kumi::tuple {-3, 5}, kwk::shape {3_c, 4_c})),
            std::ptrdiff_t {4});

  // A single dynamic width broadcasts, exactly like the static uniform rule.
  TTS_TYPE_IS(decltype(kwk::extend_t {2}), (kwk::extend_t<kwk::_>));
  TTS_EQUAL(kumi::get<0>(kwk::extend_t {2}(kumi::tuple {-3, 5}, kwk::shape {3_c, 4_c})),
            std::ptrdiff_t {-2});
  TTS_EQUAL(kumi::get<1>(kwk::extend_t {2}(kumi::tuple {-3, 5}, kwk::shape {3_c, 4_c})),
            std::ptrdiff_t {5});
};

TTS_CASE("Boundaries : a single width broadcasts, so extend_t {2} matches extend_t {2, 2}")
{
  // The uniform rule (one width) and the per-axis rule (the same width on every axis) agree on
  // the mapping, on every axis, for a 2-D position.
  kwk::shape  sh {3_c, 4_c};
  kumi::tuple pos {-3, 5};
  auto        u = kwk::extend_t {2}(pos, sh);
  auto        p = kwk::extend_t {2, 2}(pos, sh);
  TTS_EQUAL(kumi::get<0>(u), kumi::get<0>(p));
  TTS_EQUAL(kumi::get<1>(u), kumi::get<1>(p));
  TTS_EQUAL(kumi::get<0>(u), std::ptrdiff_t {-2});
  TTS_EQUAL(kumi::get<1>(u), std::ptrdiff_t {5});
};

TTS_CASE("Boundaries : the per-dimension domain is a flat window, base -N_i and extent E_i + 2N_i")
{
  using namespace kwk::literals;

  auto len = [](auto&& s, auto i) { return static_cast<std::ptrdiff_t>(get<i.value>(KWK_FWD(s))); };

  // shape {3_c, 4_c}, ghosts {2, 1} : base (-2, -1), lengths (3 + 4, 4 + 2) = (7, 6).
  {
    kwk::shape sh {3_c, 4_c};
    auto       w = kwk::extend_t {2, 1}.domain(sh);
    TTS_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(w.base)), -2);
    TTS_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<1>(w.base)), -1);
    TTS_EQUAL(len(w.box.shape(), kumi::index<0>), 7);
    TTS_EQUAL(len(w.box.shape(), kumi::index<1>), 6);
    TTS_EQUAL(len(w.box.stride(), kumi::index<0>), 1);
    TTS_EQUAL(len(w.box.stride(), kumi::index<1>), 1);
  }
};

TTS_CASE("Boundaries : a uniform extend still walks a nested position leaf-for-leaf")
{
  // A blocked shape {2, {3, 2}} with a uniform ghost of 1 : every leaf, at every nesting level,
  // is clamped into its own halo [-1, e-1+1] — the historical nested behaviour, unchanged.
  kwk::shape sh {
      2_c, kwk::shape {3_c, 2_c}
  };
  auto r = kwk::extend_t<1> {
  }(kumi::tuple {0, kumi::tuple {-1, 5}}, sh);
  TTS_EQUAL(kumi::get<0>(r), std::ptrdiff_t {0});
  TTS_EQUAL(kumi::get<0>(kumi::get<1>(r)), std::ptrdiff_t {-1});
  TTS_EQUAL(kumi::get<1>(kumi::get<1>(r)), std::ptrdiff_t {2});
};

TTS_CASE("Boundaries : an all-static extend_t is empty (EBO) and a mismatched arity is rejected")
{
  // All-static ghost widths are absorbed into constants : nothing is stored.
  TTS_CONSTEXPR_EQUAL(sizeof(kwk::extend_t<2, 1>), std::size_t {1});
  TTS_CONSTEXPR_EQUAL(sizeof(kwk::extend_t<2>), std::size_t {1});

  // A dynamic width is stored : one size_type per dynamic slot.
  TTS_CONSTEXPR_EQUAL(sizeof(kwk::extend_t<kwk::_, kwk::_>),
                      std::size_t {2} * sizeof(kwk::config::size_type));
  TTS_CONSTEXPR_EQUAL(sizeof(kwk::extend_t<2, kwk::_>), sizeof(kwk::config::size_type));

  // The width count must match the position's flat leaf count (or be a single broadcast width).
  kwk::shape sh {3_c};
  TTS_EXPECT_NOT_COMPILES(sh, { (kwk::extend_t<2, 1> {}(kumi::tuple {1}, sh)); });
  TTS_EXPECT_NOT_COMPILES(sh, { (kwk::extend_t {2, 1}.domain(sh)); });

  // A value constructor must agree with the static widths it is given (the shape/stride rule) :
  // a matching constant or a wildcard is accepted, a plain runtime value or a mismatched
  // constant is rejected. Checked with the SFINAE-safe constructibility trait.
  TTS_EXPECT((std::constructible_from<kwk::extend_t<2>, decltype(2_c)>));
  TTS_EXPECT((std::constructible_from<kwk::extend_t<2>, kwk::wildcard_t>));
  TTS_EXPECT((!std::constructible_from<kwk::extend_t<2>, int>));
  TTS_EXPECT((!std::constructible_from<kwk::extend_t<2>, decltype(3_c)>));
  TTS_EXPECT((std::constructible_from<kwk::extend_t<2, 1>, kwk::wildcard_t, decltype(1_c)>));
  TTS_EXPECT((!std::constructible_from<kwk::extend_t<2, 1>, decltype(3_c), int>));

  // A wildcard or a matching constant stands in for a static width (the shape/stride rule : a
  // plain runtime value never does), so this one compiles.
  auto w = kwk::extend_t<2, 1> {kwk::_, 1_c};
  TTS_EQUAL(kumi::get<0>(w(kumi::tuple {-3, 5}, kwk::shape {3_c, 4_c})), std::ptrdiff_t {-2});
};
