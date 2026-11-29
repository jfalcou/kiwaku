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
//   resolve(p, shape, stride) = sink( ... rule( p - base ) )    (the base is applied before the
//                                                               first physical-coordinate stage,
//                                                               or folded into the affine sink's
//                                                               constant when the sink receives
//                                                               the coordinate directly)
//   domain(shape)             = the innermost restriction's window, translated by the base
//   continuity                = a continuous quantizer guards the front (else the finite space)
//
// The base origin is a property of the chain's frame, not a stage : a trailing
// `__::base_t<Ns...>` carrier (one static or dynamic extent per flat axis). `run` skips it,
// `resolve` / `indexes` / `domain` read it off the `base()` accessor, and the composition
// re-attaches it from the left operand.
//
// The boundary rules / quantizers / traversal options live in their own headers; here the
// composition folds them into the chain and the ordering is pinned down.
//==================================================================================================

// Namespace-scope constexpr options carry a const, stripped before the role traits match.
template<typename Opt> using opt_t = std::remove_cvref_t<Opt>;

// A user boundary rule that claims no role (no leaf-role opt-in) : the roleless case the constant
// fold must not absorb. File scope : a local class cannot carry a generic member.
struct neg_t
{
  template<typename P, typename Sh> constexpr auto operator()(P p, Sh const&) const
  {
    return kumi::map([](auto t) { return -t; }, p);
  }
};

// Per-axis shape/stride reads route through the shape's own get<>.
constexpr auto len = [](auto&& s, auto i)
{ return static_cast<std::ptrdiff_t>(get<i.value>(KWK_FWD(s))); };

TTS_CASE("pipeline : the affine-only chain is the finite, 0-based default")
{
  using default_pipe = kwk::pipeline<kwk::__::affine_t>;

  // Assembling one sink collapses onto the explicit spelling of the chain — a 0-based space
  // carries no base carrier, so the plain chain type is kept verbatim.
  TTS_TYPE_IS(decltype(kwk::pipeline {kwk::affine}), (kwk::pipeline<kwk::__::affine_t>));

  // The pipeline is a pure, stateless adapter : an empty stage tuple and an empty self-property
  // base collapse to a single byte, exactly like a plain collection's carried accessor.
  TTS_CONSTEXPR_EQUAL(sizeof(default_pipe), std::size_t {1});

  // Without a continuous quantizer the space is the implicit finite one : no real coordinates.
  TTS_CONSTEXPR_EQUAL(default_pipe::continuous, false);
  TTS_EXPECT(!kwk::is_continuous_v<kwk::__::affine_t>);

  // The chain carries its facts : exactly one sink, terminal, no base.
  TTS_CONSTEXPR_EQUAL(default_pipe::sink_count, std::size_t {1});
  TTS_EXPECT(default_pipe::sink_is_last);
  TTS_EXPECT(kwk::is_traversal_v<kwk::__::affine_t>);
  TTS_EXPECT(!default_pipe::has_base);
  TTS_TYPE_IS(default_pipe::base_type, (kwk::__::base_t<>));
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

TTS_CASE("pipeline : a base carrier rides the chain as its last element")
{
  using base_pipe = kwk::pipeline<kwk::__::affine_t, kwk::__::base_t<1>>;

  // CTAD folds the trailing carrier into the stage pack : the base is a chain element (last),
  // not a separate template parameter.
  TTS_TYPE_IS(decltype(kwk::pipeline {kwk::affine, kwk::__::base_t<1> {}}), base_pipe);

  // The carrier is a property of the frame : the core is the leading prefix, the sink facts run
  // over it, and the base is read off `base()`.
  TTS_EXPECT(base_pipe::has_base);
  TTS_CONSTEXPR_EQUAL(base_pipe::base_count, std::size_t {1});
  TTS_CONSTEXPR_EQUAL(base_pipe::core_size, std::size_t {1});
  TTS_TYPE_IS(base_pipe::base_type, (kwk::__::base_t<1>));
  TTS_EXPECT(base_pipe::sink_is_last);
  TTS_EXPECT(base_pipe::base_foldable); // no stage sits between the base and the affine sink

  // A static carrier is EBO'd away : a based pipeline carries no more bytes than the 0-based one.
  TTS_CONSTEXPR_EQUAL(sizeof(base_pipe), std::size_t {1});

  constexpr auto v = base_pipe {};
  TTS_TYPE_IS(decltype(v.base()), (kwk::__::base_t<1> const&));

  // The base is folded into the affine sink's constant : dot(pos) - base * sum(stride) — no
  // per-leaf translation on the common affine path.
  {
    constexpr std::size_t r = v.resolve(kumi::tuple {3}, kwk::shape {5_c}, kwk::stride {1_c});
    TTS_CONSTEXPR_EQUAL(r, std::size_t {2}); // 3 - 1
  }
  {
    constexpr std::size_t r =
        v.resolve(kumi::tuple {2, 3}, kwk::shape {2_c, 3_c}, kwk::stride {3_c, 1_c});
    TTS_CONSTEXPR_EQUAL(r, std::size_t {5}); // (2, 3) · (3, 1) - 1 · (3 + 1)
  }
};

TTS_CASE("pipeline : a dynamic base carrier stores its origin at runtime")
{
  using dyn_pipe = kwk::pipeline<kwk::__::affine_t, kwk::__::base_t<kwk::_>>;

  TTS_TYPE_IS(decltype(kwk::pipeline {kwk::affine, kwk::__::base_t<kwk::_> {2}}), dyn_pipe);

  // A dynamic carrier stores the origin (a runtime size_type) : the pipeline is as big as that
  // one stored value.
  TTS_CONSTEXPR_EQUAL(sizeof(dyn_pipe), sizeof(kwk::config::size_type));

  dyn_pipe v {kwk::affine, kwk::__::base_t<kwk::_> {2}};

  TTS_EQUAL(static_cast<kwk::config::index_type>(get<0>(v.base().self())), 2);
  TTS_EQUAL(v.resolve(kumi::tuple {3}, kwk::shape {5_c}, kwk::stride {1_c}),
            std::size_t {1}); // 3 - 2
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

TTS_CASE("pipeline : the base applies before the boundary (below-base positions are caught)")
{
  // 1-based origin + clamp : logical 0 shifts to physical -1, which clamp projects back to 0 —
  // the sink never receives a negative offset.
  constexpr auto v = kwk::pipeline {kwk::clamp, kwk::affine, kwk::__::base_t<1> {}};

  TTS_TYPE_IS(std::remove_cvref_t<decltype(v)>,
              (kwk::pipeline<kwk::__::boundary_option<kwk::__::clamp_t>,
                             kwk::__::affine_t,
                             kwk::__::base_t<1>>));
  // The boundary sits between the base and the sink : no constant fold, the base is applied per
  // leaf to the coordinate the boundary receives.
  TTS_EXPECT(v.has_base);
  TTS_EXPECT(!v.base_foldable);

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

TTS_CASE("pipeline : a roleless rule between the base and the sink is not folded away")
{
  // The constant fold applies only when the affine sink is the chain's SOLE stage : a rule that
  // claims no role (a user `kwk::bounds` strategy) still maps the coordinate, so the base is
  // applied per leaf before it runs (the historical order), never absorbed into the sink's
  // constant.
  constexpr auto v = kwk::pipeline {kwk::bounds(neg_t {}), kwk::affine, kwk::__::base_t<1> {}};

  TTS_TYPE_IS(
      std::remove_cvref_t<decltype(v)>,
      (kwk::pipeline<kwk::__::boundary_option<neg_t>, kwk::__::affine_t, kwk::__::base_t<1>>));
  TTS_EXPECT(v.has_base);
  TTS_EXPECT(!v.base_foldable); // the rule sits between the base and the sink

  // logical 3 -> physical 2 (the base) -> the rule negates -> -2, which the affine sink wraps
  // in the element-count domain.
  constexpr std::size_t r = v.resolve(kumi::tuple {3}, kwk::shape {10_c}, kwk::stride {1_c});
  TTS_CONSTEXPR_EQUAL(r, std::size_t {0} - 2);
};

TTS_CASE("pipeline : the base applies after the quantizer front gate")
{
  // The historical continuous -> shift -> sink order : the quantizer snaps the logical coordinate,
  // the base then maps it to the physical one. round(x - 1) = round(x) - 1 for every x >= 1, so
  // only a half-tie below the base distinguishes the orders : the 0.5 tap snaps to 1 (physical 0),
  // while a fold-first chain would round 0.5 - 1 = -0.5 to -1, outside the physical domain.
  constexpr auto v = kwk::pipeline {kwk::round, kwk::affine, kwk::__::base_t<1> {}};

  TTS_TYPE_IS(std::remove_cvref_t<decltype(v)>,
              (kwk::pipeline<kwk::__::round_t, kwk::__::affine_t, kwk::__::base_t<1>>));
  TTS_EXPECT(v.continuous);
  TTS_EXPECT(!v.base_foldable); // the front gate keeps the constant fold out

  TTS_CONSTEXPR_EQUAL(v.resolve(kumi::tuple {1.6f}, kwk::shape {4_c}, kwk::stride {1_c}),
                      std::size_t {1}); // round(1.6) = 2 -> physical 1
  TTS_CONSTEXPR_EQUAL(v.resolve(kumi::tuple {0.5f}, kwk::shape {4_c}, kwk::stride {1_c}),
                      std::size_t {0}); // round(0.5) = 1 -> physical 0 : the order pin
};

TTS_CASE("pipeline : the base applies before a parametric sink")
{
  // 2x2 Z-order over offsets (0,0)->0, (0,1)->1, (1,0)->2, (1,1)->3. The fortran origin shifts the
  // logical tap, the wrap folds the out-of-range axis modulo 2, and only then the curve maps the
  // tap — the base rides through the curve, not across it.
  constexpr auto v  = kwk::pipeline {kwk::wrap, kwk::morton, kwk::__::base_t<1> {}};
  constexpr auto sh = kwk::shape {2_c, 2_c};
  constexpr auto sd = kwk::stride {2_c, 1_c};

  TTS_TYPE_IS(std::remove_cvref_t<decltype(v)>,
              (kwk::pipeline<kwk::__::boundary_option<kwk::__::wrap_t>,
                             kwk::__::morton_t,
                             kwk::__::base_t<1>>));
  TTS_EXPECT(v.parametric_sink);
  TTS_EXPECT(!v.base_foldable);

  TTS_CONSTEXPR_EQUAL(v.resolve(kumi::tuple {1, 1}, sh, sd), std::size_t {0}); // (0,0)
  TTS_CONSTEXPR_EQUAL(v.resolve(kumi::tuple {2, 1}, sh, sd), std::size_t {2}); // (1,0)
  TTS_CONSTEXPR_EQUAL(v.resolve(kumi::tuple {1, 2}, sh, sd), std::size_t {1}); // (0,1)
  TTS_CONSTEXPR_EQUAL(v.resolve(kumi::tuple {2, 2}, sh, sd), std::size_t {3}); // (1,1)

  // Below-base taps wrap before the curve : the base, the boundary and the sink all agree.
  TTS_CONSTEXPR_EQUAL(v.resolve(kumi::tuple {0, 1}, sh, sd), std::size_t {2}); // (-1,0) -> (1,0)
  TTS_CONSTEXPR_EQUAL(v.resolve(kumi::tuple {1, 0}, sh, sd), std::size_t {1}); // (0,-1) -> (0,1)
  TTS_CONSTEXPR_EQUAL(v.resolve(kumi::tuple {0, 0}, sh, sd), std::size_t {3}); // (-1,-1) -> (1,1)
  TTS_CONSTEXPR_EQUAL(v.resolve(kumi::tuple {3, 3}, sh, sd), std::size_t {0}); // (2,2) -> (0,0)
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
  // chain, so user grouping never changes the resolved type. The test stays base-free : a
  // composition inherits the base from the LEFT operand only, so a base inside an inner pipe
  // would not associate.
  TTS_TYPE_IS(decltype((kwk::floor | kwk::clamp) | kwk::affine),
              (decltype(kwk::floor | (kwk::clamp | kwk::affine))));
};

TTS_CASE("pipeline : a composition inherits the base from the left operand only")
{
  // The base is a property of the chain's entry domain : a composition carries the LEFT operand's
  // base, a base piped as a bare right-hand value lands last (where it becomes the composed base),
  // and a base carried by the right operand is dropped.
  constexpr auto lhs = kwk::pipeline {kwk::clamp, kwk::__::base_t<1> {}};
  constexpr auto rhs = kwk::clamp | kwk::affine;

  // The left operand's base rides into the composed chain, re-attached last.
  TTS_TYPE_IS(decltype(lhs | kwk::affine),
              (kwk::pipeline<kwk::__::boundary_option<kwk::__::clamp_t>,
                             kwk::__::affine_t,
                             kwk::__::base_t<1>>));

  // A bare base piped on the right lands last in the composed chain : the same composed type.
  TTS_TYPE_IS(decltype(rhs | kwk::__::base_t<1> {}),
              (kwk::pipeline<kwk::__::boundary_option<kwk::__::clamp_t>,
                             kwk::__::affine_t,
                             kwk::__::base_t<1>>));

  // A base carried by the right operand is dropped : the entry domain is the left chain's.
  TTS_TYPE_IS(decltype(kwk::clamp | kwk::pipeline {kwk::affine, kwk::__::base_t<1> {}}),
              (kwk::pipeline<kwk::__::boundary_option<kwk::__::clamp_t>, kwk::__::affine_t>));

  // The inherited base resolves as the composed chain's own.
  constexpr auto c = lhs | kwk::affine;
  TTS_CONSTEXPR_EQUAL(c.resolve(kumi::tuple {6}, kwk::shape {5_c}, kwk::stride {1_c}),
                      std::size_t {4}); // 6 - 1 = 5 -> clamp -> 4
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
// carries stages before it (the piped chain carries no base, so it reads the restriction's window
// unshifted).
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

// A base carrier translates the window into the logical domain : the identity region of a base-1
// space is [1, E), and a base-1 extend<2> reports [-1, E + 3).
{
  auto w = (kwk::pipeline {kwk::affine, kwk::__::base_t<1> {}}).domain(kwk::shape {5_c});
  TTS_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(w.base)), 1);
  TTS_EQUAL(len(w.box.shape(), kumi::index<0>), 5);
  TTS_EQUAL(len(w.box.stride(), kumi::index<0>), 1);
}
{
  auto w =
      (kwk::pipeline {kwk::extend<2>, kwk::affine, kwk::__::base_t<1> {}}).domain(kwk::shape {5_c});
  TTS_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(w.base)), -1);
  TTS_EQUAL(len(w.box.shape(), kumi::index<0>), 9);
}
// A base past INT_MAX translates the window base exactly in the 64-bit domain (no narrowing, no
// signed overflow) : base 2^31 + extend<1> reports 2^31 - 1, base 3e9 reports 3e9.
{
  auto w = (kwk::pipeline {kwk::extend<1>, kwk::affine, kwk::__::base_t<2147483648u> {}})
               .domain(kwk::shape {5_c});
  TTS_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(w.base)), 2147483647L);
}
{
  auto w = (kwk::pipeline {kwk::affine, kwk::__::base_t<3000000000u> {}}).domain(kwk::shape {5_c});
  TTS_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(w.base)), 3000000000L);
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

  // A base carrier is the starting point of the enumeration : a base-1 space enumerates [1, E + 1),
  // and a base-1 extend<2> enumerates [1, E + 3).
  auto b1 = kwk::pipeline {kwk::affine, kwk::__::base_t<1> {}};
  {
    std::size_t count = 0;
    for(auto i: b1.indexes(0, kwk::shape {5_c}))
    {
      TTS_EQUAL(static_cast<std::ptrdiff_t>(i), static_cast<std::ptrdiff_t>(count) + 1);
      ++count;
    }
    TTS_EQUAL(count, std::size_t {5});
  }
  auto e1 = kwk::pipeline {kwk::extend<2>, kwk::affine, kwk::__::base_t<1> {}};
  {
    std::size_t count = 0;
    for(auto i: e1.indexes(0, kwk::shape {5_c}))
    {
      TTS_EQUAL(static_cast<std::ptrdiff_t>(i), static_cast<std::ptrdiff_t>(count) + 1);
      ++count;
    }
    TTS_EQUAL(count, std::size_t {9});
  }
  // A base past INT_MAX enumerates from its exact origin : the start is read in the 64-bit
  // domain, not narrowed to the coordinate domain.
  {
    auto        b     = kwk::pipeline {kwk::affine, kwk::__::base_t<3000000000u> {}};
    std::size_t count = 0;
    for(auto i: b.indexes(0, kwk::shape {5_c}))
    {
      TTS_EQUAL(static_cast<std::ptrdiff_t>(i), static_cast<std::ptrdiff_t>(count) + 3000000000L);
      ++count;
    }
    TTS_EQUAL(count, std::size_t {5});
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
