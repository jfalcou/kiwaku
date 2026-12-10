//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>
#include <vector>

//==================================================================================================
// Collection indexes : the public `collection->indexes(dim)` range enumerates the 0-based index
// domain of dimension `dim`. The domain is a property of the shape, never of the storage order :
//==================================================================================================

TTS_CASE("Indexes : 1D range covers every element, view and table, static and dynamic shape")
{
  using namespace kwk::literals;

  int         ref[ 7 ] = {0, 1, 2, 3, 4, 5, 6};

  auto        v        = kwk::view(kwk::source = ref, kwk::shape {7_c});
  std::size_t count    = 0;
  for(auto i: v->indexes(0))
  {
    TTS_EQUAL(v[ i ], ref[ i ]);
    ++count;
  }
  TTS_EQUAL(count, static_cast<std::size_t>(v->size()));

  std::vector<int> src(7);
  for(std::size_t k = 0; k < src.size(); ++k) src[ k ] = static_cast<int>(k);

  auto t = kwk::table(kwk::source = src, kwk::shape {7_c});
  count  = 0;
  for(auto i: t->indexes(0))
  {
    TTS_EQUAL(t[ i ], static_cast<int>(i));
    ++count;
  }
  TTS_EQUAL(count, static_cast<std::size_t>(t->size()));

  // Runtime (dynamic) shape : the range length follows the runtime extent.
  int  sz = 7;
  auto w  = kwk::view(kwk::source = ref, kwk::shape {sz});
  count   = 0;
  for(auto i: w->indexes(0))
  {
    TTS_EQUAL(w[ i ], ref[ i ]);
    ++count;
  }
  TTS_EQUAL(count, 7u);
};

TTS_CASE("Indexes : row-major nesting visits flat memory in ascending order")
{
  using namespace kwk::literals;

  std::vector<int> src(6);
  for(std::size_t k = 0; k < src.size(); ++k) src[ k ] = static_cast<int>(k);

  // Cells hold their own flat offset : a scan's value sequence reads back the physical order.
  auto t = kwk::table(kwk::source = src, kwk::shape {2_c, 3_c});
  TTS_EQUAL(t->stride(), (kwk::to_stride(kwk::shape {2_c, 3_c}, kwk::order::row_major)));

  std::vector<int> seen;
  for(auto i: t->indexes(0))
    for(auto j: t->indexes(1)) seen.push_back(t[ i, j ]);

  int const expected[ 6 ] = {0, 1, 2, 3, 4, 5};
  TTS_EQUAL(seen.size(), 6u);
  for(std::size_t k = 0; k < seen.size(); ++k) TTS_EQUAL(seen[ k ], expected[ k ]);
};

TTS_CASE("Indexes : the nesting picks the visit order, the storage order does not")
{
  using namespace kwk::literals;

  std::vector<int> src(6);
  for(std::size_t k = 0; k < src.size(); ++k) src[ k ] = static_cast<int>(k);
  auto             t = kwk::table(kwk::source = src, kwk::shape {2_c, 3_c});

  // Column-major nesting over the same row-major table : the same cells, a strided visit order.
  std::vector<int> seen;
  for(auto j: t->indexes(1))
    for(auto i: t->indexes(0)) seen.push_back(t[ i, j ]);

  int const expected[ 6 ] = {0, 3, 1, 4, 2, 5};
  TTS_EQUAL(seen.size(), 6u);
  for(std::size_t k = 0; k < seen.size(); ++k) TTS_EQUAL(seen[ k ], expected[ k ]);

  // A column-major *storage* table : the physical layout flips (stride (3,1) -> (1,2)) and the
  // flat order of the bytes is re-ordered, yet `indexes` still enumerates the very same domain.
  auto cw = kwk::table(
      kwk::source = src, kwk::shape {2_c, 3_c}, kwk::storage_order = kwk::order::column_major);
  TTS_EQUAL(cw->stride(), (kwk::to_stride(kwk::shape {2_c, 3_c}, kwk::order::column_major)));
  TTS_EQUAL(cw->shape(), t->shape());

  std::vector<int> cm;
  for(auto i: cw->indexes(0))
    for(auto j: cw->indexes(1)) cm.push_back(cw[ i, j ]);

  // Column-major memory : logical (i,j) sits at i + 2j, so the source bytes read back re-ordered.
  int const cm_expected[ 6 ] = {0, 2, 4, 1, 3, 5};
  TTS_EQUAL(cm.size(), 6u);
  for(std::size_t k = 0; k < cm.size(); ++k) TTS_EQUAL(cm[ k ], cm_expected[ k ]);
};

TTS_CASE("Indexes : slicing an index range selects strided and bounded sub-ranges (1D)")
{
  using namespace kwk::literals;

  int  ref[ 7 ] = {10, 20, 30, 40, 50, 60, 70};
  auto v        = kwk::view(kwk::source = ref, kwk::shape {7_c});

  auto check    = [ & ](auto slc, kwk::config::index_type const* expected, std::size_t n)
  {
    std::size_t k = 0;
    for(auto i: v->indexes(0)[ slc ])
    {
      TTS_EQUAL(i, expected[ k ]);
      TTS_EQUAL(v[ i ], ref[ i ]);
      ++k;
    }
    TTS_EQUAL(k, n);
  };

  // Strided sub-ranges with explicit bounds : {2, 4}, then the concrete-bound equivalent of
  // every(2) over the whole extent : {0, 2, 4, 6}.
  kwk::config::index_type const e1[ 2 ] = {2, 4};
  check(kwk::slicer {2, 6, 2}, e1, 2);

  kwk::config::index_type const e2[ 4 ] = {0, 2, 4, 6};
  check(kwk::slicer {0, 7, 2}, e2, 4);

  // Bounded heads and tails on a length-7 range : drop_first(2) is between(2, 7) and
  // drop_last(2) is between(0, 5) when the bounds are written out explicitely.
  kwk::config::index_type const e3[ 5 ] = {2, 3, 4, 5, 6};
  check(kwk::between(2, 7), e3, 5);

  kwk::config::index_type const e4[ 5 ] = {0, 1, 2, 3, 4};
  check(kwk::between(0, 5), e4, 5);

  kwk::config::index_type const e5[ 3 ] = {0, 1, 2};
  check(kwk::first(3), e5, 3);

  kwk::config::index_type const e6[ 4 ] = {1, 2, 3, 4};
  check(kwk::between(1, 5), e6, 4);

  kwk::config::index_type const e7[ 1 ] = {3};
  check(kwk::at(3), e7, 1);
};

TTS_CASE("Indexes : end-based slicer factories compose over the index range (1D)")
{
  using namespace kwk::literals;

  int  ref[ 7 ] = {10, 20, 30, 40, 50, 60, 70};
  auto v        = kwk::view(kwk::source = ref, kwk::shape {7_c});

  auto check    = [ & ](auto slc, kwk::config::index_type const* expected, std::size_t n)
  {
    std::size_t k = 0;
    for(auto i: v->indexes(0)[ slc ])
    {
      TTS_EQUAL(i, expected[ k ]);
      TTS_EQUAL(v[ i ], ref[ i ]);
      ++k;
    }
    TTS_EQUAL(k, n);
  };

  // The end-based factories express their bounds against the extent : the composition must
  // resolve the `kwk::end` extremum against the domain's length (7), never at index 0.
  kwk::config::index_type const e1[ 4 ] = {0, 2, 4, 6};
  check(kwk::every(2), e1, 4);

  kwk::config::index_type const e2[ 5 ] = {2, 3, 4, 5, 6};
  check(kwk::drop_first(2), e2, 5);

  kwk::config::index_type const e3[ 5 ] = {0, 1, 2, 3, 4};
  check(kwk::drop_last(2), e3, 5);

  // `last(i)` has an extremum START (`end - i`) : it must resolve against the concrete stop of
  // the enclosing range (7 -> 5), not fall back to the zero-resolution (which would read -2).
  kwk::config::index_type const e4[ 2 ] = {5, 6};
  check(kwk::last(2), e4, 2);

  kwk::config::index_type const e5[ 1 ] = {6};
  check(kwk::last(1), e5, 1);

  // Chained composition: every(2) then drop_last(1) yields {0, 2, 4}, the same result whether the
  // end-bound resolves before or after the chain.
  kwk::config::index_type const e6[ 3 ] = {0, 2, 4};
  check(kwk::every(2)[ kwk::drop_last(1) ], e6, 3);
};

TTS_CASE("Indexes : composed slicer bounds map onto the outer run (1D)")
{
  using namespace kwk::literals;

  int  ref[ 7 ] = {10, 20, 30, 40, 50, 60, 70};
  auto v        = kwk::view(kwk::source = ref, kwk::shape {7_c});

  auto check    = [ & ](auto slc, kwk::config::index_type const* expected, std::size_t n)
  {
    std::size_t k = 0;
    for(auto i: v->indexes(0)[ slc ])
    {
      TTS_EQUAL(i, expected[ k ]);
      TTS_EQUAL(v[ i ], ref[ i ]);
      ++k;
    }
    TTS_EQUAL(k, n);
  };

  // An extremum descriptor resolves against the COMPOSED run, never the raw extent : on the
  // `{2, 7, 1}` sub-run `{2, 3, 4, 5, 6}` the "last 2" are the elements 5 and 6. A resolution
  kwk::config::index_type const c1[ 2 ] = {5, 6};
  check(kwk::slicer {2, 7, 1}[ kwk::last(2) ], c1, 2);

  // Same on the stop side : `drop_last(2)` keeps `{2, 3, 4}` — the end-bound must be written
  // against the composed slot count (5), not the raw extent (7).
  kwk::config::index_type const c2[ 3 ] = {2, 3, 4};
  check(kwk::slicer {2, 7, 1}[ kwk::drop_last(2) ], c2, 3);

  // The explicit-bound spelling of the same sub-run composes identically.
  kwk::config::index_type const c3[ 2 ] = {5, 6};
  check(kwk::between(2, 7)[ kwk::last(2) ], c3, 2);

  // A `last` deeper than the run is clipped to the run's start : `last(8)` on a 7-slot range
  // reads as the full range (the resolved slots clamp into `[0, L]`).
  kwk::config::index_type const c4[ 7 ] = {0, 1, 2, 3, 4, 5, 6};
  check(kwk::last(8), c4, 7);

  // On an EVEN extent, an extremum deferred by a previous composition still resolves against
  // the composed slot count : `{0, 2, 4, 6}` drops its last step to `{0, 2, 4}`.
  int                     ref8[ 8 ] = {0, 1, 2, 3, 4, 5, 6, 7};
  auto                    v8        = kwk::view(kwk::source = ref8, kwk::shape {8_c});
  std::size_t             k         = 0;
  kwk::config::index_type c5[ 3 ]   = {0, 2, 4};
  for(auto i: v8->indexes(0)[ kwk::every(2)[ kwk::drop_last(1) ] ])
  {
    TTS_EQUAL(i, c5[ k ]);
    TTS_EQUAL(v8[ i ], ref8[ i ]);
    ++k;
  }
  TTS_EQUAL(k, std::size_t {3});

  // A CONCRETE inner descriptor is an emit index of the outer run and maps back by the OUTER
  // step : `{2, 6, 2}` over the extent-7 run selects its emits 2 and 4 (the composed slicer
  kwk::config::index_type const c6[ 2 ] = {2, 4};
  check(kwk::slicer {0, 7, 1}[ kwk::slicer {2, 6, 2} ], c6, 2);

  // An unsigned-typed outer bound composes warning-clean: the slot domain stays signed, so last(2)
  // selects {5, 6} without an overflow.
  kwk::config::index_type const u1[ 2 ] = {5, 6};
  check(kwk::slicer {0ul, 7ul, 1ul}[ kwk::last(2) ], u1, 2);

  // The same unsigned spelling over an extent-8 run selects `{6, 7}` — the reviewer's exact
  // failing value, exercised through the extent-8 view `v8`.
  kwk::config::index_type u2[ 2 ] = {6, 7};
  std::size_t             k3      = 0;
  for(auto i: v8->indexes(0)[ kwk::slicer {0ul, 8ul, 1ul}[ kwk::last(2) ] ])
  {
    TTS_EQUAL(i, u2[ k3 ]);
    TTS_EQUAL(v8[ i ], ref8[ i ]);
    ++k3;
  }
  TTS_EQUAL(k3, std::size_t {2});

  // The stepwise chain writes each composition against a concrete run in turn : the `every(2)`
  // run `{0, 2, 4, 6}` then its last 2 are `{4, 6}`. A start-side extremum resolves against
  std::size_t             k2      = 0;
  kwk::config::index_type c7[ 2 ] = {4, 6};
  for(auto i: v->indexes(0)[ kwk::every(2) ][ kwk::last(2) ])
  {
    TTS_EQUAL(i, c7[ k2 ]);
    TTS_EQUAL(v[ i ], ref[ i ]);
    ++k2;
  }
  TTS_EQUAL(k2, std::size_t {2});
};

TTS_CASE("Indexes : 2D index-space slicing trims both dimensions")
{
  using namespace kwk::literals;

  std::vector<int> src(6);
  for(std::size_t k = 0; k < src.size(); ++k) src[ k ] = static_cast<int>(k);
  auto        w             = kwk::table(kwk::source = src, kwk::shape {2_c, 3_c});

  // Row 0 (every(2) over extent 2) crossed with columns 1..2 (between(1,3) over extent 3).
  int const   expected[ 2 ] = {1, 2};
  std::size_t k             = 0;
  for(auto i: w->indexes(0)[ kwk::every(2) ])
    for(auto j: w->indexes(1)[ kwk::between(1, 3) ])
    {
      TTS_EQUAL((w[ i, j ]), expected[ k ]);
      ++k;
    }
  TTS_EQUAL(k, 2u);
};

TTS_CASE("Indexes : reversed slicers iterate and compose against the tail (1D)")
{
  using namespace kwk::literals;

  int  ref[ 7 ] = {10, 20, 30, 40, 50, 60, 70};
  auto v        = kwk::view(kwk::source = ref, kwk::shape {7_c});

  auto check =
      [ & ](
          auto w, int const* src, auto slc, kwk::config::index_type const* expected, std::size_t n)
  {
    std::size_t k = 0;
    for(auto i: w->indexes(0)[ slc ])
    {
      TTS_EQUAL(i, expected[ k ]);
      TTS_EQUAL(w[ i ], src[ i ]);
      ++k;
    }
    TTS_EQUAL(k, n);
  };

  // A reversed run `A = {6, 0, -1}` emits `{6, 5, 4, 3, 2, 1}` : the extremum factories resolve
  // against its 7-slot descent, so `first(3)` takes the head, `last(2)` the tail, `every(2)`
  kwk::config::index_type const r1[ 3 ] = {6, 5, 4};
  check(v, ref, kwk::slicer {6, 0, -1}[ kwk::first(3) ], r1, 3);

  kwk::config::index_type const r2[ 2 ] = {1, 0};
  check(v, ref, kwk::slicer {6, 0, -1}[ kwk::last(2) ], r2, 2);

  kwk::config::index_type const r3[ 4 ] = {6, 4, 2, 0};
  check(v, ref, kwk::slicer {6, 0, -1}[ kwk::every(2) ], r3, 4);

  // The composed runs are ordinary slicers : their map-only spellings land identically, and a
  // full reversal `{6, -1, -1}` lines up with `slice_extent`'s descent-to-0 convention (7).
  kwk::config::index_type const m1[ 3 ] = {6, 5, 4};
  check(v, ref, kwk::slicer {6, 3, -1}, m1, 3);

  kwk::config::index_type const m2[ 2 ] = {1, 0};
  check(v, ref, kwk::slicer {1, -1, -1}, m2, 2);

  kwk::config::index_type const m3[ 4 ] = {6, 4, 2, 0};
  check(v, ref, kwk::slicer {6, -2, -2}, m3, 4);

  kwk::config::index_type const m4[ 7 ] = {6, 5, 4, 3, 2, 1, 0};
  check(v, ref, kwk::slicer {6, -1, -1}, m4, 7);
  TTS_EQUAL(kwk::slice_extent(7, kwk::slicer {6, -1, -1}), 7);

  // A CONCRETE inner descriptor maps by the outer step, exactly like an ascending run : on the
  // `{6, 0, -1}` descent, `between(1,5)` maps the `[1,5)` slot window along the run.
  kwk::config::index_type const c1[ 4 ] = {5, 4, 3, 2};
  check(v, ref, kwk::slicer {6, 0, -1}[ kwk::between(1, 5) ], c1, 4);

  kwk::config::index_type const c2[ 3 ] = {5, 4, 3};
  check(v, ref, kwk::slicer {6, 0, -1}[ kwk::slicer {1, 4, 1} ], c2, 3);

  kwk::config::index_type const c3[ 2 ] = {4, 2};
  check(v, ref, kwk::slicer {6, 0, -1}[ kwk::slicer {2, 6, 2} ], c3, 2);

  // An extremum START deferred through `end - i` maps by the COMPOSED step once `end` itself is
  // concrete : `{end-2, end, 2}` on the extent-7 run reads slots `{2, 4}` stepped by 2 -> {4, 6}.
  kwk::config::index_type const q1[ 2 ] = {4, 6};
  check(v, ref, kwk::slicer {kwk::end - 2, kwk::end, 2}, q1, 2);

  // An even extent descends identically: the 8-slot run resolves the same factories against its own
  // descent.
  int                           ref8[ 8 ] = {0, 1, 2, 3, 4, 5, 6, 7};
  auto                          v8        = kwk::view(kwk::source = ref8, kwk::shape {8_c});

  kwk::config::index_type const e1[ 3 ]   = {7, 6, 5};
  check(v8, ref8, kwk::slicer {7, 0, -1}[ kwk::first(3) ], e1, 3);

  kwk::config::index_type const e2[ 2 ] = {1, 0};
  check(v8, ref8, kwk::slicer {7, 0, -1}[ kwk::last(2) ], e2, 2);

  // The every(2) descent of an even run ends exactly at 0 : `{7, 5, 3, 1}` and its map-only
  // spelling, with `slice_extent` agreeing (ceil((7+1)/2) = 4).
  kwk::config::index_type const e3[ 4 ] = {7, 5, 3, 1};
  check(v8, ref8, kwk::slicer {7, 0, -1}[ kwk::every(2) ], e3, 4);
  check(v8, ref8, kwk::slicer {7, -1, -2}, e3, 4);
  TTS_EQUAL(kwk::slice_extent(8, kwk::slicer {7, -1, -2}), 4);

  // A negative inner step on an ASCENDING outer run composes to a descending run : the slot
  // window maps by the outer step and keeps the composed step (its stop stays exclusive).
  kwk::config::index_type const n1[ 2 ] = {2, 1};
  check(v, ref, kwk::slicer {0, 7, 1}[ kwk::slicer {2, 0, -1} ], n1, 2);

  // The full span of a descent composes to the descent-to-0 run : the composed stop lands one
  // composed step under the outer stop, and the clamp keeps it.
  kwk::config::index_type const n2[ 7 ] = {6, 5, 4, 3, 2, 1, 0};
  check(v, ref, kwk::slicer {6, 0, -1}[ kwk::slicer {0, 7, 1} ], n2, 7);
};

TTS_CASE("Indexes : a read-only const source iterates the same index range")
{
  using namespace kwk::literals;

  float const cref[ 5 ] = {1.f, 2.f, 3.f, 4.f, 5.f};
  auto        w         = kwk::view(kwk::source = cref, kwk::shape {5_c});
  TTS_EXPECT_NOT_COMPILES(w, { w[ 0 ] = 3.f; });

  std::size_t count = 0;
  for(auto i: w->indexes(0))
  {
    TTS_EQUAL(w[ i ], cref[ i ]);
    ++count;
  }
  TTS_EQUAL(count, 5u);
};

TTS_CASE("Indexes : a descending composed stop clamps in the widened signed domain (1D)")
{
  using namespace kwk::literals;

  // An outer stop one above INT_MIN with a two-unit composed magnitude wraps the
  // `upper - |sstep|` bound in the narrow index domain (to a bogus INT_MAX), which a too-deep
  constexpr auto outer    = kwk::slicer {0, -2147483647_c, -1_c};
  constexpr auto inner    = kwk::slicer {0, 1_c, -2_c};
  constexpr auto composed = outer[ inner ];
  TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(get<0>(composed)), std::ptrdiff_t {0});
  TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(get<1>(composed)), std::ptrdiff_t {-1});
  TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(get<2>(composed)), std::ptrdiff_t {2});
};
