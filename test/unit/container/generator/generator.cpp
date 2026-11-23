//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>
#include <kumi/tuple.hpp>
#include <cmath>

using namespace kwk::literals;
using namespace kwk::__;

//==================================================================================================
// J6 : generator-backed tables (function-defined spaces, no storage).
//
// A `kwk::generator(f, ...)` never owns memory : `f` IS the value sink of the collection, taking
// precedence over the bundle and consuming whatever the view resolves — the flat element index.
// The builder derives the shape from the callable's own option (its single dynamic dimension)
// when no explicit `kwk::shape` is given. The bag option `kwk::callable` is the public setting
// for the same space; the factory is the canonical spelling.
//
// Slicing a function-backed space has no pointer to re-point : the slice shift rides the packed
// callable as a carried value (an `offset_callable` re-basing every read onto the parent's flat
// domain), so a sub-view reads exactly the parent's values over the sliced window.
//==================================================================================================

// A generator that reports the flat index it is handed (the view's resolved output).
constexpr auto flat_index = [](auto n) { return static_cast<int>(n); };

// A constant generator : ignores its input and yields 1.0.
constexpr auto one        = [](auto...) { return 1.0; };

// A generator yielding `float` : used to pin the collection's value_type to the generator's return.
constexpr auto ramp_float = [](auto n) { return static_cast<float>(n); };

// A stateful, non-C++-default-constructible callable : proves the callable is stored BY VALUE in
// the callable option (not as a non-type template parameter, which would forbid any data members).
struct scaled_ramp
{
  int scale; // captured state (no default member initializer -> not default-constructible)

  constexpr explicit scaled_ramp(int s)
      : scale(s)
  {
  }
  constexpr int operator()(auto n) const { return static_cast<int>(n) * scale; }
};

TTS_CASE("J6 - the generator factory derives its shape from the callable option")
{
  // No explicit shape : the documented single dynamic dimension from `shape_of(callable)` is used.
  auto t = kwk::generator(flat_index);
  TTS_EQUAL(t->ndim, 1);
  TTS_EQUAL(t->size(), 0); // wildcard dimension : extent unknown until given explicitly
};

TTS_CASE("J6 - 1D generator table reads through scalar access")
{
  auto t = kwk::generator(flat_index, kwk::shape {4_c});
  TTS_EQUAL(t->ndim, 1);
  TTS_EQUAL(t->size(), 4);

  // The callable is the sink, receiving the flat index resolved by the view.
  TTS_EQUAL(t[ 0 ], 0);
  TTS_EQUAL(t[ 1 ], 1);
  TTS_EQUAL(t[ 2 ], 2);
  TTS_EQUAL(t[ 3 ], 3);
};

TTS_CASE("J6 - 2D generator table reads the resolved flat index")
{
  auto t = kwk::generator(flat_index, kwk::shape {3_c, 4_c});
  TTS_EQUAL(t->ndim, 2);
  TTS_EQUAL(t->size(), 12);

  // The view flattens (i, j) over stride{4,1} -> N = i*4 + j; the callable sees N directly
  // (no reconstruction of the coordinate pair).
  TTS_EQUAL(static_cast<int>(t[ 0, 0 ]), 0);
  TTS_EQUAL(static_cast<int>(t[ 0, 3 ]), 3);
  TTS_EQUAL(static_cast<int>(t[ 1, 0 ]), 4);
  TTS_EQUAL(static_cast<int>(t[ 2, 2 ]), 10);
  TTS_EQUAL(static_cast<int>(t[ 2, 3 ]), 11);
};

TTS_CASE("J6 - a stateful / capturing callable is stored by value")
{
  // The `scale` is captured state : the table reads scale * index. The callable is not
  // default-constructible and carries a data member, so this only works if the option stores the
  // callable by value rather than as a non-type template argument.
  auto t = kwk::generator(scaled_ramp {3}, kwk::shape {4_c});
  TTS_TYPE_IS(typename decltype(t)::value_type, int);
  TTS_EQUAL(t[ 0 ], 0);
  TTS_EQUAL(t[ 1 ], 3);
  TTS_EQUAL(t[ 2 ], 6);
  TTS_EQUAL(t[ 3 ], 9);

  // The exposed `->generator()` yields the exact callable, state included.
  TTS_EQUAL(t->generator().scale, 3);
};

TTS_CASE("J6 - state is value-semantic (independent across instantiations)")
{
  // Two tables built from the same callable type but different captured scale stay independent.
  auto a = kwk::generator(scaled_ramp {2}, kwk::shape {4_c});
  auto b = kwk::generator(scaled_ramp {5}, kwk::shape {4_c});
  TTS_EQUAL(a[ 3 ], 6);
  TTS_EQUAL(b[ 3 ], 15);
};

TTS_CASE("J6 - a generator table never allocates storage")
{
  // A constant generator ignoring coordinates : any position yields 1.0.
  auto t = kwk::generator(one, kwk::shape {4_c});
  // A function-backed table owns no storage : the byte world is a type-level derivation from the
  // axes (an empty, EBO-able value), so the whole table EBOs to one byte.
  TTS_EQUAL(sizeof(t), std::size_t {1});
  // No `->storage()` exists for a function-backed space; instead the backing callable terminal is
  // exposed through `->generator()` (returning the exact callable the table was built from).
  TTS_EXPECT_NOT_COMPILES(t, { t->storage(); });
  TTS_TYPE_IS(decltype(t->generator()), std::remove_cvref_t<decltype(one)>);
  TTS_EQUAL(t[ 0 ], 1.0);
  TTS_EQUAL(t[ 3 ], 1.0);
};

TTS_CASE("J6 - the callable is the collection's value sink (reads resolve through it)")
{
  auto t = kwk::generator(flat_index, kwk::shape {4_c});

  // The pack's terminal is the callable : `->generator()` yields the exact callable the table
  // was built from (there is no storage to read, so nothing else can terminate the chain), and
  // every read feeds the resolved flat index into it.
  TTS_TYPE_IS(decltype(t->generator()), std::remove_cvref_t<decltype(flat_index)>);
  TTS_EQUAL(t[ 0 ], 0);
  TTS_EQUAL(t[ 3 ], 3);
};

TTS_CASE("J6 - the collection's value_type is the callable's own return type")
{
  // The callable's return type drives the kind, so a table's element type matches what `f`
  // yields — not a `real64` default. A callable returning `float` gives a `float` table.
  auto t = kwk::generator(ramp_float, kwk::shape {4_c});
  TTS_TYPE_IS(typename decltype(t)::value_type, float);
  TTS_TYPE_IS(decltype(t)::impl_type::kind_t, float);

  // An integral callable gives an integral element type (this is the case that previously fell
  // back to `double`).
  auto i = kwk::generator(flat_index, kwk::shape {4_c});
  TTS_TYPE_IS(typename decltype(i)::value_type, int);
};

TTS_CASE("J6 - a boundary composes with the callable through the accessor chain")
{
  // `tile` + callable : out-of-range logical indices are wrapped to physical ones first, and only
  // then does the callable terminal read the flattened (physical) index — proving the callable
  // lives at the read end of the same staged pipeline as the boundary.
  auto t = kwk::generator(flat_index, kwk::shape {4_c}, kwk::wrap);

  TTS_EQUAL(t[ 0 ], 0);
  TTS_EQUAL(t[ 3 ], 3);
  TTS_EQUAL(t[ 4 ], 0);  // tile : 4 -> 0, callable sees the physical 0
  TTS_EQUAL(t[ -1 ], 3); // tile : -1 -> 3, callable sees the physical 3
};

TTS_CASE("J6 - the kwk::callable bag option still builds the same function-backed space")
{
  // The option is public and equivalent to the factory : `kwk::table(kwk::callable = f)` and
  // `kwk::generator(f)` pack the same value-sink terminal and read identically.
  auto t = kwk::table(kwk::callable = flat_index, kwk::shape {4_c});
  auto g = kwk::generator(flat_index, kwk::shape {4_c});
  TTS_TYPE_IS(decltype(t), decltype(g));
  TTS_EQUAL(t[ 0 ], 0);
  TTS_EQUAL(t[ 3 ], 3);
};

TTS_CASE("J6 - generator_t pins the factory's result type")
{
  auto t     = kwk::generator(flat_index, kwk::shape {4_c});
  using t4_t = kwk::generator_t<decltype(flat_index), decltype(kwk::shape {4_c})>;
  TTS_TYPE_IS(t4_t, decltype(t));
};

TTS_CASE("J6 - a function-backed sub-view carries the slice shift in the packed callable")
{
  // Slicing a function-backed table has no blob to re-point : the shift rides the packed callable
  // as a carried value, re-basing every read onto the parent's flat domain. Over shape {2,2,3}
  // (SoA strides {6,3,1}) tile (i,j) starts at flat i*6 + j*3, so the tile reads the parent's
  // values, not a fresh 0-based window.
  auto t = kwk::generator(flat_index, kwk::shape {2, 2, 3});

  for(int i = 0; i < 2; ++i)
  {
    for(int j = 0; j < 2; ++j)
    {
      auto curr_tile = t[ i, j ];
      for(int ti = 0; ti < 3; ++ti)
      {
        TTS_EQUAL(curr_tile[ ti ], i * 6 + j * 3 + ti);
      }
    }
  }
};

TTS_CASE("J6 - a 1-D slicer sub-view rebases reads onto the parent flat domain")
{
  auto t = kwk::generator(flat_index, kwk::shape {8_c});

  // The slicer {2, 6, 1} window spans the parent's flat [2, 6) : local k reads flat 2 + k.
  auto s = t[ kwk::slicer {2, 6, 1} ];
  TTS_EQUAL(s->size(), 4u);
  TTS_EQUAL(s[ 0 ], 2);
  TTS_EQUAL(s[ 3 ], 5);

  // A strided slicer keeps its step in the sub-view's stride : local k reads flat 1 + 2k.
  auto st = t[ kwk::slicer {1, 8, 2} ];
  TTS_EQUAL(st->size(), 4u);
  TTS_EQUAL(st[ 0 ], 1);
  TTS_EQUAL(st[ 3 ], 7);
};

TTS_CASE("J6 - a 2-D partial index sub-view rebases onto its row")
{
  auto t   = kwk::generator(flat_index, kwk::shape {3_c, 4_c});

  // t[1] is row 1 : shape {4}, re-based onto the parent's flat 4.
  auto row = t[ 1 ];
  TTS_EQUAL(row->size(), 4u);
  TTS_EQUAL(row[ 0 ], 4);
  TTS_EQUAL(row[ 3 ], 7);

  // The chained scalar read composes the shifts : t[1][0] is the parent's flat (1, 0).
  TTS_EQUAL(t[ 1 ][ 0 ], 4);
};

TTS_CASE("J6 - a slice of a slice composes the carried offsets")
{
  auto t  = kwk::generator(flat_index, kwk::shape {10_c});

  // s1 spans the parent's flat [2, 8); s2 = s1[{1, 4, 1}] spans [3, 6).
  auto s1 = t[ kwk::slicer {2, 8, 1} ];
  auto s2 = s1[ kwk::slicer {1, 4, 1} ];
  TTS_EQUAL(s2->size(), 3u);
  TTS_EQUAL(s2[ 0 ], 3);
  TTS_EQUAL(s2[ 2 ], 5);
};

TTS_CASE("J6 - a sub-view keeps the parent's kind, value type and callable terminal")
{
  auto t = kwk::generator(ramp_float, kwk::shape {2, 2, 3});
  auto s = t[ 0, 1 ]; // shape {3}, re-based onto the parent's flat 3

  TTS_TYPE_IS(typename decltype(s)::value_type, float);
  TTS_TYPE_IS(decltype(s)::impl_type::kind_t, float);
  TTS_EQUAL(s[ 2 ], 5.f);

  // The packed terminal is the offset-carrying re-wrap of the parent's callable, and it still
  // opts into the generator role.
  TTS_TYPE_IS(decltype(s->generator()), offset_callable<std::remove_cvref_t<decltype(ramp_float)>>);
  TTS_CONSTEXPR_EQUAL(kwk::is_generator_v<decltype(s->generator())>, true);
};
