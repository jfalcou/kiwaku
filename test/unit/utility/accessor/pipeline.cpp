//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

#include <cstddef>
#include <type_traits>

using namespace kwk::literals;

//==================================================================================================
// The pipeline core : the positional `kwk::pipeline<Stages...>` — a coordinate flows through the
// composed stages (left to right) into the affine sink that maps it onto a flat element offset.
//
//   resolve(p, shape, stride) = sink( ... rule( base_shift(p) ) )    (stages in chain order)
//   domain(shape)             = the innermost restriction's window    (the boundary's box)
//   continuity                = a continuous quantizer guards the front (else the finite space)
//
// The boundary rules / origin shifts / traversal options live in their own headers; here the
// composition folds them into the chain and the ordering is pinned down.
//==================================================================================================

// Namespace-scope constexpr options carry a const, stripped before the role traits match.
template<typename Opt> using opt_t = std::remove_cvref_t<Opt>;

// Per-axis shape/stride reads route through the shape's own get<>.
constexpr auto len                 = [](auto&& s, auto i)
{ return static_cast<std::ptrdiff_t>(get<i.value>(KWK_FWD(s))); };

TTS_CASE("pipeline : the affine-only chain is the finite, 0-based default")
{
  using default_pipe = kwk::pipeline<kwk::__::affine_t>;

  // Assembling one sink collapses onto the explicit spelling of the chain.
  TTS_TYPE_IS(decltype(kwk::pipeline {kwk::affine}), (kwk::pipeline<kwk::__::affine_t>));

  // The pipeline is a pure, stateless adapter : an empty stage tuple and an empty self-property
  // base collapse to a single byte, exactly like a plain collection's carried accessor.
  TTS_CONSTEXPR_EQUAL(sizeof(default_pipe), std::size_t {1});

  // Without a continuous quantizer the space is the implicit finite one : no real coordinates.
  TTS_CONSTEXPR_EQUAL(default_pipe::continuous, false);
  TTS_EXPECT(!kwk::is_continuous_v<kwk::__::affine_t>);

  // The chain carries its facts : exactly one sink, terminal.
  TTS_CONSTEXPR_EQUAL(default_pipe::sink_count, std::size_t {1});
  TTS_EXPECT(default_pipe::sink_is_last);
  TTS_EXPECT(kwk::is_traversal_v<kwk::__::affine_t>);
};

TTS_CASE("pipeline : resolve maps a logical position onto a flat element offset")
{
  constexpr auto v = kwk::pipeline {kwk::affine};

  // 1D : the plain 0-based dot against a unit stride.
  {
    constexpr std::size_t r = v.resolve(kumi::tuple {3}, kwk::shape {4_c}, kwk::stride {1_c});
    TTS_CONSTEXPR_EQUAL(r, std::size_t {3});
  }

  // 2D row-major : flat = i * 3 + j.
  {
    constexpr std::size_t r =
        v.resolve(kumi::tuple {1, 2}, kwk::shape {2_c, 3_c}, kwk::stride {3_c, 1_c});
    TTS_CONSTEXPR_EQUAL(r, std::size_t {5});
  }

  // A (possibly nested) position flattens against the flattened stride : the inner product reads
  // every leaf uniformly.
  {
    constexpr std::size_t r = v.resolve(
        kumi::tuple {
            1, kumi::tuple {2, 0}
    },
        kwk::shape {2_c, 3_c},
        kwk::stride {6_c, 3_c, 1_c});
    TTS_CONSTEXPR_EQUAL(r, std::size_t {12}); // 1*6 + 2*3 + 0*1
  }
};

TTS_CASE("pipeline : a base shift as the leading adapter moves the logical origin")
{
  // shifted_base<1> : logical physical = logical - 1 per axis (fortran-style 1-based indexing).
  constexpr auto v = kwk::shifted_base<1> | kwk::affine;

  {
    constexpr std::size_t r = v.resolve(kumi::tuple {3}, kwk::shape {5_c}, kwk::stride {1_c});
    TTS_CONSTEXPR_EQUAL(r, std::size_t {2}); // 3 - 1
  }
  {
    constexpr std::size_t r =
        v.resolve(kumi::tuple {2, 3}, kwk::shape {2_c, 3_c}, kwk::stride {3_c, 1_c});
    TTS_CONSTEXPR_EQUAL(r, std::size_t {5}); // (1, 2) · (3, 1)
  }

  // The shift is the front adapter of the chain, before any boundary.
  TTS_TYPE_IS(std::remove_cvref_t<decltype(v)>,
              (kwk::pipeline<kwk::__::shifted_base_t<1>, kwk::__::affine_t>));
};

TTS_CASE("pipeline : a restriction boundary remaps out-of-range positions before the sink")
{
  constexpr auto clamp_pipe = kwk::clamp | kwk::affine;

  // clamp projects onto [0, extent - 1] first, then the sink flattens.
  {
    constexpr std::size_t r =
        clamp_pipe.resolve(kumi::tuple {-1}, kwk::shape {4_c}, kwk::stride {1_c});
    TTS_CONSTEXPR_EQUAL(r, std::size_t {0});
  }
  {
    constexpr std::size_t r =
        clamp_pipe.resolve(kumi::tuple {7}, kwk::shape {4_c}, kwk::stride {1_c});
    TTS_CONSTEXPR_EQUAL(r, std::size_t {3});
  }
  {
    constexpr std::size_t r =
        clamp_pipe.resolve(kumi::tuple {-1, 5}, kwk::shape {2_c, 3_c}, kwk::stride {3_c, 1_c});
    TTS_CONSTEXPR_EQUAL(r, std::size_t {2}); // clamp -> (0, 2) -> 0*3 + 2
  }

  // wrap folds periodically, in range and out.
  constexpr auto wrap_pipe = kwk::wrap | kwk::affine;
  {
    constexpr std::size_t r =
        wrap_pipe.resolve(kumi::tuple {4}, kwk::shape {4_c}, kwk::stride {1_c});
    TTS_CONSTEXPR_EQUAL(r, std::size_t {0});
  }
  {
    constexpr std::size_t r =
        wrap_pipe.resolve(kumi::tuple {-1}, kwk::shape {4_c}, kwk::stride {1_c});
    TTS_CONSTEXPR_EQUAL(r, std::size_t {3});
  }
};

TTS_CASE("pipeline : the base shift runs before the boundary (below-base positions are caught)")
{
  // 1-based origin + clamp : logical 0 shifts to physical -1, which clamp projects back to 0 —
  // the sink never receives a negative offset.
  constexpr auto v = kwk::shifted_base<1> | kwk::clamp | kwk::affine;

  {
    constexpr std::size_t r = v.resolve(kumi::tuple {0}, kwk::shape {5_c}, kwk::stride {1_c});
    TTS_CONSTEXPR_EQUAL(r, std::size_t {0}); // 0 - 1 = -1 -> clamp -> 0
  }
  {
    constexpr std::size_t r = v.resolve(kumi::tuple {1}, kwk::shape {5_c}, kwk::stride {1_c});
    TTS_CONSTEXPR_EQUAL(r, std::size_t {0}); // 1 - 1 = 0 -> clamp -> 0
  }
  {
    constexpr std::size_t r = v.resolve(kumi::tuple {6}, kwk::shape {5_c}, kwk::stride {1_c});
    TTS_CONSTEXPR_EQUAL(r, std::size_t {4}); // 6 - 1 = 5 -> clamp -> 4
  }
};

TTS_CASE("pipeline : a composed chain stays a valid pipeline")
{
  using chain_t = decltype(kwk::clamp | kwk::affine);

  // One sink, terminal, no continuous quantizer for an integral coordinate.
  TTS_TYPE_IS(chain_t,
              (kwk::pipeline<kwk::__::boundary_option<kwk::__::clamp_t>, kwk::__::affine_t>));
  TTS_CONSTEXPR_EQUAL(chain_t::sink_count, std::size_t {1});
  TTS_EXPECT(chain_t::sink_is_last);
  TTS_CONSTEXPR_EQUAL(chain_t::continuous_count, std::size_t {0});
  TTS_CONSTEXPR_EQUAL(chain_t::continuous, false);

  // The role traits classify the composing options.
  TTS_EXPECT(kwk::is_restriction_v<opt_t<decltype(kwk::clamp)>>);
  TTS_EXPECT(kwk::is_restriction_v<opt_t<decltype(kwk::wrap)>>);

  // `|` composes both orders : stage | stage | stage and stage | (stage | sink) fold the same
  // chain, so user grouping never changes the resolved type.
  TTS_TYPE_IS(decltype((kwk::shifted_base<1> | kwk::clamp) | kwk::affine),
              (decltype(kwk::shifted_base<1> | (kwk::clamp | kwk::affine))));
};

TTS_CASE("pipeline : domain(shape) reports the identity window of the innermost restriction")
{// default chain : the plain extent [0, E) with base 0 and unit stride.
 {auto w = kwk::pipeline {kwk::affine}.domain(kwk::shape {5_c});
TTS_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(w.base)), 0);
TTS_EQUAL(len(w.box.shape(), kumi::index<0>), 5);
TTS_EQUAL(len(w.box.stride(), kumi::index<0>), 1);
}

// clamp keeps the whole base cell as the identity window.
{
  auto w = (kwk::clamp | kwk::affine).domain(kwk::shape {4_c});
  TTS_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(w.base)), 0);
  TTS_EQUAL(len(w.box.shape(), kumi::index<0>), 4);
  TTS_EQUAL(len(w.box.stride(), kumi::index<0>), 1);
}

// extend<N> widens the window by 2N and shifts it left by N (the halo), even when the chain
// carries stages before it (here the default base shift 1 is elided by construction, so the
// piped chain reads the restriction's window).
{
  auto w = (kwk::extend<2> | kwk::affine).domain(kwk::shape {5_c});
  TTS_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(w.base)), -2);
  TTS_EQUAL(len(w.box.shape(), kumi::index<0>), 9);
  TTS_EQUAL(len(w.box.stride(), kumi::index<0>), 1);
}

// A per-dimension extend widens each axis by its own width : the window is read off the stage
// *value* (a const member), flat, with base -N_i and extent E_i + 2N_i per axis.
{
  auto w = (kwk::extend<2, 1> | kwk::affine).domain(kwk::shape {3_c, 4_c});
  TTS_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(w.base)), -2);
  TTS_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<1>(w.base)), -1);
  TTS_EQUAL(len(w.box.shape(), kumi::index<0>), 7);
  TTS_EQUAL(len(w.box.shape(), kumi::index<1>), 6);
}
}
;

TTS_CASE("pipeline : indexes(dim, shape) enumerates the domain of that dimension")
{
  // The plain extent : the identity window of the default chain enumerates [0, E).
  auto v = kwk::pipeline {kwk::affine};
  {
    std::size_t count = 0;
    for(auto i: v.indexes(0, kwk::shape {5_c}))
    {
      TTS_EQUAL(static_cast<std::ptrdiff_t>(i), static_cast<std::ptrdiff_t>(count));
      ++count;
    }
    TTS_EQUAL(count, std::size_t {5});
  }

  // Per-dimension extents in a 2D shape.
  {
    std::size_t ni = 0, nj = 0;
    for(auto i: v.indexes(0, kwk::shape {2_c, 3_c}))
    {
      static_cast<void>(i);
      ++ni;
    }
    for(auto j: v.indexes(1, kwk::shape {2_c, 3_c}))
    {
      static_cast<void>(j);
      ++nj;
    }
    TTS_EQUAL(ni, std::size_t {2});
    TTS_EQUAL(nj, std::size_t {3});
  }

  // extend<2> widens the enumerated range to E + 2N = 9.
  auto e = kwk::extend<2> | kwk::affine;
  {
    std::size_t count = 0;
    for(auto i: e.indexes(0, kwk::shape {5_c}))
    {
      static_cast<void>(i);
      ++count;
    }
    TTS_EQUAL(count, std::size_t {9});
  }
};

TTS_CASE("pipeline : the pipeline is its own property value (field protocol)")
{
  auto v = kwk::pipeline {kwk::affine};

  // `accessor()` returns the pipeline's own sub-object : the pack reaches the carried chain
  // verbatim.
  TTS_TYPE_IS(decltype(v.accessor()), (kwk::pipeline<kwk::__::affine_t>&));

  // The self-affecting option protocol : a pipeline answers its own identifier (the `layout_t`
  // pattern), so a sub-view / field view carries it in the option bag.
  TTS_TYPE_IS(decltype(v(kwk::__::accessor_id {})), (kwk::pipeline<kwk::__::affine_t>&));
};
