//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
/*
  Layout access coherence (Phase 1).

  Layout is the STATIC memory description : a pure (shape, stride) pair, optionally nested, that
  carries no state and no addressing/`put` behaviour of its own. The only thing a layout knows how
  to do is be read "hierarchy by hierarchy" through the shared mechanical procedure
  `kumi::inner_product(kumi::flatten_all(index), kumi::flatten_all(stride), 0)` : map a (possibly
  nested) index onto its flat element offset.

  These tests lock in the three invariants the rest of the accessor stack relies on :

    - Test 2 (slice coherence) : a slice is a view sharing parent storage and differing only by an
      index pre-composition. For every valid slice index j,
          inner_product(flatten(j), flatten(slice.stride)) + base ==
          inner_product(flatten(A(j)), flatten(parent.stride))
      where A(j) = origin + step . j. Verified for a plain stride, a strided step, a slice of a
      slice, and a transpose (permuted strides).

    - Test 3 (injectivity) : distinct valid indices give distinct offsets; for a compact layout the
      offset set covers exactly [0, size).

    - Test 9 (ragged smoke) : validity (contains) and addressing (read) are SEPARATE concerns that
      do not assume a rectangular box with constant stride. A toy ragged accessor expressed purely
      as `valid(i,j) && read(i,j)` slots straight in without any rectangular/shape machinery.

  No box-drawing characters, per the project convention.
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/utility.hpp>

#include <array>
#include <set>

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
TTS_CASE("Layout access : flat read over a flat/sliced layout hierarchy")
{
  using namespace kwk::literals;

  {
    // Row-major 6x7 : offset == 7*i + j.
    auto const sd = kwk::stride {7_c, 1_c};
    TTS_EQUAL(kumi::inner_product(kumi::flatten_all(kumi::tuple {0, 0}), kumi::flatten_all(sd), 0),
              0);
    TTS_EQUAL(kumi::inner_product(kumi::flatten_all(kumi::tuple {0, 6}), kumi::flatten_all(sd), 0),
              6);
    TTS_EQUAL(kumi::inner_product(kumi::flatten_all(kumi::tuple {1, 0}), kumi::flatten_all(sd), 0),
              7);
    TTS_EQUAL(kumi::inner_product(kumi::flatten_all(kumi::tuple {2, 3}), kumi::flatten_all(sd), 0),
              17);
    TTS_EQUAL(kumi::inner_product(kumi::flatten_all(kumi::tuple {5, 6}), kumi::flatten_all(sd), 0),
              41);
  }

  { // - walks nested (tiled/blocked) strides
    // Nested stride { {60,20}, {5,1} } : offset == 60*a + 20*b + 5*c + d.
    auto const sd = kwk::stride {
        kwk::stride {60_c, 20_c},
         kwk::stride { 5_c,  1_c}
    };
    TTS_EQUAL(kumi::inner_product(kumi::flatten_all(kumi::tuple {
                                      kumi::tuple {1, 2},
                                       kumi::tuple {3, 4}
    }),
                                  kumi::flatten_all(sd),
                                  0),
              119);
    TTS_EQUAL(kumi::inner_product(kumi::flatten_all(kumi::tuple {
                                      kumi::tuple {0, 0},
                                       kumi::tuple {0, 0}
    }),
                                  kumi::flatten_all(sd),
                                  0),
              0);
  }

  { // - works with any integral index type (dynamic positions)
    auto const sd = kwk::stride {7, 1};
    for(auto i = 0; i < 6; ++i)
      for(auto j = 0; j < 7; ++j)
        TTS_EQUAL(
            kumi::inner_product(kumi::flatten_all(kumi::tuple {i, j}), kumi::flatten_all(sd), 0),
            7 * i + j);
  }
};

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
TTS_CASE("Layout access : slice coherence")
{
  using namespace kwk::literals;

  auto const parent = kwk::layout {
      kwk::shape {6_c, 7_c},
       kwk::stride {7_c, 1_c}
  };

  { // - plain strided slice (origin + step == 1)
    // drop_first(2) on rows, between(1,6) on columns : origin (2,1), stride (7,1), shape (4,5).
    auto const sliced = parent[ kwk::drop_first(2), kwk::between(1, 6) ];
    auto const origin = kumi::get<0>(sliced);
    auto const sl     = kumi::get<1>(sliced);

    for(auto r = 0; r < 4; ++r)
      for(auto c = 0; c < 5; ++c)
        TTS_EQUAL(kumi::inner_product(kumi::flatten_all(kumi::tuple {2 + r, 1 + c}),
                                      kumi::flatten_all(parent.stride()),
                                      0),
                  kumi::inner_product(
                      kumi::flatten_all(kumi::tuple {r, c}), kumi::flatten_all(sl.stride()), 0) +
                      kumi::inner_product(
                          kumi::flatten_all(origin), kumi::flatten_all(parent.stride()), 0));
  }

  { // - strided step (step == 2)
    // drop_first(2) on rows, slicer{1,6,2} on columns : origin (2,1), stride (7,2), shape (4,3).
    auto const sliced = parent[ kwk::drop_first(2), kwk::slicer {1, 6, 2} ];
    auto const origin = kumi::get<0>(sliced);
    auto const sl     = kumi::get<1>(sliced);

    for(auto r = 0; r < 4; ++r)
      for(auto c = 0; c < 3; ++c)
        TTS_EQUAL(kumi::inner_product(kumi::flatten_all(kumi::tuple {2 + r, 1 + 2 * c}),
                                      kumi::flatten_all(parent.stride()),
                                      0),
                  kumi::inner_product(
                      kumi::flatten_all(kumi::tuple {r, c}), kumi::flatten_all(sl.stride()), 0) +
                      kumi::inner_product(
                          kumi::flatten_all(origin), kumi::flatten_all(parent.stride()), 0));
  }

  { // - slice of a slice composes the index map with no extra layer
    auto const parent1 = kwk::layout {kwk::shape {10_c}, kwk::stride {1_c}};

    // A slice : drop the two leading elements (origin offset 2).
    auto const sliced  = parent1[ kwk::drop_first(2) ];
    auto const o1      = kumi::get<0>(sliced);
    auto const v1      = kumi::get<1>(sliced);
    TTS_EQUAL(kumi::inner_product(kumi::flatten_all(o1), kumi::flatten_all(parent1.stride()), 0),
              2);
    TTS_EQUAL(v1.size(), 8);

    // A slice of v1 : keep every other element (stride 2, origin offset 0 relative to v1).
    auto const sliced2 = v1[ kwk::every(2) ];
    auto const o2      = kumi::get<0>(sliced2);
    auto const v2      = kumi::get<1>(sliced2);
    (void)o2;
    TTS_EQUAL(v2.size(), 4);

    for(auto k = 0; k < 4; ++k)
      TTS_EQUAL(
          kumi::inner_product(
              kumi::flatten_all(kumi::tuple {2 + 2 * k}), kumi::flatten_all(parent1.stride()), 0),
          kumi::inner_product(
              kumi::flatten_all(kumi::tuple {k}), kumi::flatten_all(v2.stride()), 0) +
              kumi::inner_product(kumi::flatten_all(o1), kumi::flatten_all(parent1.stride()), 0));
  }

  { // - transpose (permuted strides) maps the swapped index
    auto const trans = kwk::layout {
        kwk::shape {7_c, 6_c},
         kwk::stride {1_c, 7_c}
    };

    for(auto i = 0; i < 7; ++i)
      for(auto j = 0; j < 6; ++j)
        // trans[i,j] reads parent[j,i]
        TTS_EQUAL(kumi::inner_product(
                      kumi::flatten_all(kumi::tuple {i, j}), kumi::flatten_all(trans.stride()), 0),
                  kumi::inner_product(kumi::flatten_all(kumi::tuple {j, i}),
                                      kumi::flatten_all(parent.stride()),
                                      0));
  }
  // phase 1 note : slicing a NESTED (tiled) parent with flat slicers is the slice x topology rule,
  // deferred to a later phase; nested-axis reads are covered by the first case above.
};

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
TTS_CASE("Layout access : injectivity, distinct valid indices reach distinct offsets")
{
  using namespace kwk::literals;

  { // - row-major is bijective onto [0, size)
    auto const l = kwk::layout {
        kwk::shape {6_c, 7_c},
         kwk::stride {7_c, 1_c}
    };
    std::set<std::size_t> seen;
    for(auto i = 0; i < 6; ++i)
      for(auto j = 0; j < 7; ++j)
        seen.insert(static_cast<std::size_t>(kumi::inner_product(
            kumi::flatten_all(kumi::tuple {i, j}), kumi::flatten_all(l.stride()), 0)));
    TTS_EQUAL(seen.size(), 42u);
    TTS_EQUAL(*seen.begin(), 0u);
    TTS_EQUAL(*seen.rbegin(), 41u);
  }

  { // - column-major is bijective onto [0, size)
    auto const l = kwk::layout {
        kwk::shape {4_c, 3_c},
         kwk::stride {1_c, 4_c}
    };
    std::set<std::size_t> seen;
    for(auto i = 0; i < 4; ++i)
      for(auto j = 0; j < 3; ++j)
        seen.insert(static_cast<std::size_t>(kumi::inner_product(
            kumi::flatten_all(kumi::tuple {i, j}), kumi::flatten_all(l.stride()), 0)));
    TTS_EQUAL(seen.size(), 12u);
    TTS_EQUAL(*seen.begin(), 0u);
    TTS_EQUAL(*seen.rbegin(), 11u);
  }

  { // - a gapped (non-compact) stride stays injective but does not cover the interval
    // stride (7,2) : overlapping columns produce distinct offsets but leaves gaps.
    auto const l = kwk::layout {
        kwk::shape {6_c, 7_c},
         kwk::stride {7_c, 2_c}
    };
    std::set<std::size_t> seen;
    for(auto i = 0; i < 6; ++i)
      for(auto j = 0; j < 7; ++j)
        seen.insert(static_cast<std::size_t>(kumi::inner_product(
            kumi::flatten_all(kumi::tuple {i, j}), kumi::flatten_all(l.stride()), 0)));
    TTS_EQUAL(seen.size(), 42u);
    // some gap exists : max offset exceeds size-1 (41) for the overlapping layout
    TTS_EXPECT(*seen.rbegin() > 41u);
  }
};

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
TTS_CASE("Layout access : ragged smoke")
{
  // A toy ragged accessor : row 0 has 2 elements, row 1 has 4, row 2 has 3. Addressing is a
  // prefix-sum row-offset table - no rectangular box, no constant stride anywhere.
  struct ragged_accessor
  {
    std::array<std::size_t, 4> row_off_ {0, 2, 6, 9}; // prefix sums over the row lengths
    std::size_t                rows_ = 3;

    // Validity : this index is inside the (ragged) index set.
    constexpr bool             valid(std::size_t i, std::size_t j) const noexcept
    {
      return i < rows_ && j < (row_off_[ i + 1 ] - row_off_[ i ]);
    }

    // Addressing : flat element offset for a KNOWN-valid index.
    constexpr std::size_t read(std::size_t i, std::size_t j) const noexcept
    {
      return row_off_[ i ] + j;
    }
  };

  ragged_accessor const r;

  // Row extents are ragged : 2 / 4 / 3, not a rectangular box.
  TTS_EQUAL(r.valid(0, 1), true);
  TTS_EQUAL(r.valid(0, 2), false); // row 0 has only 2 elements
  TTS_EQUAL(r.valid(1, 3), true);
  TTS_EQUAL(r.valid(1, 4), false); // row 1 has 4 elements
  TTS_EQUAL(r.valid(2, 2), true);
  TTS_EQUAL(r.valid(2, 3), false); // row 2 has 3 elements
  TTS_EQUAL(r.valid(3, 0), false); // no row 3

  // Addressing maps each valid (i, j) to a distinct element, row-major through the offset table.
  std::set<std::size_t> seen;
  for(std::size_t i = 0; i < 3; ++i)
    for(std::size_t j = 0; j < (r.row_off_[ i + 1 ] - r.row_off_[ i ]); ++j)
    {
      TTS_EXPECT(r.valid(i, j));
      seen.insert(r.read(i, j));
    }

  // Exactly 9 distinct elements covering [0, 9).
  TTS_EQUAL(seen.size(), 9u);
  TTS_EQUAL(*seen.begin(), 0u);
  TTS_EQUAL(*seen.rbegin(), 8u);
};

TTS_CASE("Layout access : indices split a layout, and slicers or wildcards slice it")
{
  using namespace kwk::literals;
  using kwk::_;
  auto const l = kwk::layout {
      kwk::shape {3_c, 4_c},
       kwk::stride {4_c, 1_c}
  };

  auto const [ lead, rest ] = l[ 1 ];
  TTS_EQUAL(lead.shape(), (kwk::shape {3_c}));
  TTS_EQUAL(rest.shape(), (kwk::shape {4_c}));
  TTS_EQUAL(rest.stride(), (kwk::stride {1_c}));
  TTS_EQUAL((l[ 1, 2 ].shape()), l.shape());
  TTS_EQUAL((kumi::get<1>(l[ _, _ ]).shape()), l.shape());
  TTS_EQUAL((kumi::get<1>(l[ _, 2 ]).shape()), (kwk::shape {3_c, 1_c}));
};
