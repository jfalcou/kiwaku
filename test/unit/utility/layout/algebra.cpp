//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
/*
  Layout algebra : hand-verified tensor cases for the mutually-inverse operator pairs in
  `kwk::layout` (see `include/kiwaku/utility/layout.hpp`, "Layout algebra" section).

  Four arithmetic operators form two inverse pairs :
    - `*` (tensor / direct product) and `/` (tiled divide) : `(A * B) / B == A`.
    - `+` (block-diagonal sum) and `-` (inverse)           : `(A + B) - B == A`.
  Two logical operators build combined layouts without scaling :
    - `&&` = merge = nested two-block build (same as `+`).
    - `||` = concatenation (disjoint union of modes).
  `%` is the shape-remainder / complement, `coalesce()` (== unary `*`) flattens, and `make_layout`
  derives a canonical stride from a shape and a compile-time storage order.

  Coverground (every produced ``layout`` is verified against the cosize invariant, i.e.
  `cosize(L) == L.stride().cosize(L.shape())`) :

  - 2x3 x 4x5 tensor product (contiguous : cosize == size == 120).
  - unequal-rank tensor products : (2x3) x 4 and 4 x (2x3) (contiguous).
  - tiled divide round trips : `(A*B)/B == A` and `((A*B)/B)*B == A*B`.
  - block-diagonal sum `+` and its inverse `-` (strip trailing block).
  - `&&` blocked build equals `+`; `||` concatenation.
  - `%` shape remainder / complement.
  - `coalesce()` / unary `*` flattening; `make_layout` canonical strides.
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/utility.hpp>

namespace
{
  // Guard : a layout must satisfy cosize(L) == L.stride().cosize(L.shape()).
  template<typename L> void check_invariant(L const& l)
  {
    TTS_EQUAL(l.cosize(), l.stride().cosize(l.shape()));
  }
}

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
TTS_CASE("Layout algebra : tensor product, 2x3 * 4x5 == { {2,3}, {4,5} } / { {60,20}, {5,1} }")
{
  using namespace kwk::literals;

  auto A = kwk::layout {
      kwk::shape {2_c, 3_c},
       kwk::stride {3_c, 1_c}
  }; // 2x3 row-major
  auto B = kwk::layout {
      kwk::shape {4_c, 5_c},
       kwk::stride {5_c, 1_c}
  }; // 4x5 row-major

  auto P = A * B;

  TTS_EQUAL(P.shape(),
            (kwk::shape {
                kwk::shape {2_c, 3_c},
                 kwk::shape {4_c, 5_c}
  }));
  TTS_EQUAL(P.stride(),
            (kwk::stride {
                kwk::stride {60_c, 20_c},
                 kwk::stride { 5_c,  1_c}
  }));
  TTS_EQUAL(P.size(), 120);
  TTS_EQUAL(P.cosize(), 120);
  check_invariant(P);

  TTS_EQUAL(get<0>(get<0>(P.stride())).value, 60);
};

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
TTS_CASE("Layout algebra : tensor product, arbitrary ranks (2x3 * 4 and 4 * 2x3)")
{
  using namespace kwk::literals;

  auto A = kwk::layout {
      kwk::shape {2_c, 3_c},
       kwk::stride {3_c, 1_c}
  };         // size 6
  auto C = kwk::layout {kwk::shape {4_c}, kwk::stride {1_c}}; // size 4

  auto P = A * C;
  TTS_EQUAL(P.shape(),
            (kwk::shape {
                kwk::shape {2_c, 3_c},
                 kwk::shape {4_c}
  }));
  TTS_EQUAL(P.stride(),
            (kwk::stride {
                kwk::stride {12_c, 4_c},
                 kwk::stride {1_c}
  }));
  TTS_EQUAL(P.size(), 24);
  TTS_EQUAL(P.cosize(), 1 + 1 * 12 + 2 * 4 + 3 * 1); // 24
  check_invariant(P);

  auto Q = C * A;
  TTS_EQUAL(Q.shape(),
            (kwk::shape {
                kwk::shape {4_c},
                 kwk::shape {2_c, 3_c}
  }));
  TTS_EQUAL(Q.stride(),
            (kwk::stride {
                kwk::stride {6_c},
                 kwk::stride {3_c, 1_c}
  }));
  TTS_EQUAL(Q.size(), 24);
  TTS_EQUAL(Q.cosize(), 1 + 3 * 6 + 1 * 3 + 2 * 1); // 24
  check_invariant(Q);
};

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
TTS_CASE("Layout algebra : tiled divide, (A*B)/B == A and ((A*B)/B)*B == A*B")
{
  using namespace kwk::literals;

  auto A = kwk::layout {
      kwk::shape {2_c, 3_c},
       kwk::stride {3_c, 1_c}
  };
  auto B = kwk::layout {
      kwk::shape {4_c, 5_c},
       kwk::stride {5_c, 1_c}
  };
  auto C = kwk::layout {kwk::shape {4_c}, kwk::stride {1_c}};

  auto P = A * B;

  auto Q = P / B;
  TTS_EQUAL(Q.shape(), (kwk::shape {2_c, 3_c}));
  TTS_EQUAL(Q.stride(), (kwk::stride {3_c, 1_c}));
  check_invariant(Q);

  auto RR = Q * B;
  TTS_EQUAL(RR.shape(), P.shape());
  TTS_EQUAL(RR.stride(), P.stride());

  auto Q2 = (A * C) / C;
  TTS_EQUAL(Q2.shape(), (kwk::shape {2_c, 3_c}));
  TTS_EQUAL(Q2.stride(), (kwk::stride {3_c, 1_c}));
  check_invariant(Q2);
};

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
TTS_CASE("Layout algebra : block-diagonal sum and its inverse")
{
  using namespace kwk::literals;

  auto A = kwk::layout {
      kwk::shape {2_c, 3_c},
       kwk::stride {3_c, 1_c}
  };
  auto B = kwk::layout {
      kwk::shape {4_c, 5_c},
       kwk::stride {5_c, 1_c}
  };

  auto S = A + B;

  TTS_EQUAL(S.shape(),
            (kwk::shape {
                kwk::shape {2_c, 3_c},
                 kwk::shape {4_c, 5_c}
  }));
  TTS_EQUAL(S.stride(),
            (kwk::stride {
                kwk::stride {3_c, 1_c},
                 kwk::stride {5_c, 1_c}
  }));
  TTS_EQUAL(S.size(), 120);
  TTS_EQUAL(S.cosize(), 25);
  check_invariant(S);

  auto back_a = S - B;
  TTS_EQUAL(back_a.shape(), A.shape());
  TTS_EQUAL(back_a.stride(), A.stride());
  check_invariant(back_a);
};

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
TTS_CASE("Layout algebra : logical build (&&) and concatenation (||)")
{
  using namespace kwk::literals;

  auto A = kwk::layout {
      kwk::shape {2_c, 3_c},
       kwk::stride {3_c, 1_c}
  };
  auto B = kwk::layout {
      kwk::shape {4_c, 5_c},
       kwk::stride {5_c, 1_c}
  };

  auto And = A && B;
  TTS_EQUAL(And.shape(), (A + B).shape());
  TTS_EQUAL(And.stride(), (A + B).stride());
  check_invariant(And);

  auto Or = A || B;
  TTS_EQUAL(Or.shape(), (kwk::shape {2_c, 3_c, 4_c, 5_c}));
  TTS_EQUAL(Or.stride(), (kwk::stride {3_c, 1_c, 5_c, 1_c}));
  TTS_EQUAL(Or.cosize(), 1 + 1 * 3 + 2 * 1 + 3 * 5 + 4 * 1); // 25
  check_invariant(Or);
};

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
TTS_CASE("Layout algebra : remainder/complement (%)")
{
  using namespace kwk::literals;

  auto Big  = kwk::layout {kwk::shape {10_c}, kwk::stride {1_c}};
  auto Tile = kwk::layout {kwk::shape {3_c}, kwk::stride {1_c}};

  auto rem  = Big % Tile;
  TTS_EQUAL(rem.shape(), (kwk::shape {10_c % 3_c})); // shape {1}
  TTS_EQUAL(rem.stride(), (kwk::stride {1_c}));
  TTS_EQUAL(rem.size(), 1);
  check_invariant(rem);

  auto Big2 = kwk::layout {
      kwk::shape {7_c, 8_c},
       kwk::stride {8_c, 1_c}
  };
  auto rem2 = Big2 % Tile;
  TTS_EQUAL(rem2.shape(), (kwk::shape {7_c % 3_c, 8_c % 3_c})); // shape {1, 2}
  TTS_EQUAL(rem2.size(), 2);
  check_invariant(rem2);
};

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
TTS_CASE("Layout algebra : coalesce (flatten) and make_layout")
{
  using namespace kwk::literals;

  auto A = kwk::layout {
      kwk::shape {2_c, 3_c},
       kwk::stride {3_c, 1_c}
  };
  auto B = kwk::layout {
      kwk::shape {4_c, 5_c},
       kwk::stride {5_c, 1_c}
  };

  auto merged = A && B;
  auto flat   = merged.coalesce();
  TTS_EQUAL(flat.shape(), (kwk::shape {2_c, 3_c, 4_c, 5_c}));
  TTS_EQUAL(flat.stride(), (kwk::stride {3_c, 1_c, 5_c, 1_c}));
  TTS_EQUAL(flat.shape(), (A || B).shape());
  TTS_EQUAL(flat.stride(), (A || B).stride());
  check_invariant(flat);

  auto flat2 = *A;
  TTS_EQUAL(flat2.shape(), A.shape());
  TTS_EQUAL(flat2.stride(), A.stride());
  check_invariant(flat2);

  auto L = kwk::make_layout(kwk::shape {2_c, 3_c}, kwk::order::row_major);
  TTS_EQUAL(L.stride(), (kwk::stride {3_c, 1_c}));
  TTS_EQUAL(L.cosize(), 6);
  check_invariant(L);

  auto Lc = kwk::make_layout(kwk::shape {2_c, 3_c}, kwk::order::column_major);
  TTS_EQUAL(Lc.stride(), (kwk::stride {1_c, 2_c}));
  TTS_EQUAL(Lc.cosize(), 6);
  check_invariant(Lc);

  auto Ld = kwk::make_layout(kwk::shape {2_c, 3_c}, kwk::stride {3_c, 1_c});
  TTS_EQUAL(Ld.shape(), A.shape());
  TTS_EQUAL(Ld.stride(), A.stride());
  check_invariant(Ld);
};

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
TTS_CASE("Layout algebra : is_compact (external trait)")
{
  using namespace kwk::literals;

  auto row = kwk::layout {
      kwk::shape {2_c, 3_c},
       kwk::stride {3_c, 1_c}
  }; // cosize 6 == size 6
  auto col = kwk::layout {
      kwk::shape {2_c, 3_c},
       kwk::stride {1_c, 2_c}
  }; // cosize 6 == size 6
  TTS_EQUAL(kwk::is_compact(row), true);
  TTS_EQUAL(kwk::is_compact(col), true);

  auto A = kwk::layout {
      kwk::shape {2_c, 3_c},
       kwk::stride {3_c, 1_c}
  };
  auto B = kwk::layout {
      kwk::shape {4_c, 5_c},
       kwk::stride {5_c, 1_c}
  };
  TTS_EQUAL(kwk::is_compact(A * B), true);

  auto gap = kwk::layout {
      kwk::shape {2_c, 3_c},
       kwk::stride {1_c, 1_c}
  };
  TTS_EQUAL(kwk::is_compact(gap), false);

  TTS_EQUAL(kwk::is_compact(A + B), false);

  TTS_EQUAL(kwk::is_compact(kwk::make_layout(kwk::shape {2_c, 3_c}, kwk::order::row_major)), true);
};

TTS_CASE("Layout algebra : is_compact (packing, not just span)")
{
  using namespace kwk::literals;

  {
    auto overlap = kwk::layout {
        kwk::shape {2_c, 2_c, 3_c},
         kwk::stride {3_c, 2_c, 3_c}
    };
    TTS_EQUAL(overlap.cosize(), overlap.size()); // the span check alone says compact...
    TTS_EQUAL(kwk::is_compact(overlap), false);  // ...but the map overlaps and leaves holes.
  }
  {
    auto negative = kwk::layout {
        kwk::shape { 2_c, 3_c},
         kwk::stride {-1_c, 3_c}
    };
    TTS_EQUAL(negative.cosize(), negative.size());
    TTS_EQUAL(kwk::is_compact(negative), false);
  }

  auto perm = kwk::layout {
      kwk::shape {2_c, 2_c, 3_c},
       kwk::stride {1_c, 2_c, 4_c}
  };
  TTS_EQUAL(kwk::is_compact(perm), true);

  TTS_EQUAL(kwk::is_compact(kwk::layout {
                kwk::shape {1_c, 3_c},
                 kwk::stride {0_c, 1_c}
  }),
            true);
  TTS_EQUAL(kwk::is_compact(kwk::layout {
                kwk::shape {2_c, 2_c},
                 kwk::stride {0_c, 1_c}
  }),
            false);

  TTS_EQUAL(kwk::is_compact(kwk::layout {
                kwk::shape {1_c, 1_c},
                 kwk::stride {0_c, 7_c}
  }),
            true);

  TTS_EQUAL(
      (kwk::is_compact(kwk::layout {
          kwk::shape {2_c,  kwk::shape {2_c, 3_c}},
           kwk::stride {6_c, kwk::stride {3_c, 1_c}}
  })),
      true);
  TTS_EQUAL(
      (kwk::is_compact(kwk::layout {
          kwk::shape {2_c,  kwk::shape {2_c, 3_c}},
           kwk::stride {3_c, kwk::stride {2_c, 3_c}}
  })),
      false);

  {
    int e = 2, s0 = 1, s1 = 2;
    TTS_EQUAL(kwk::is_compact(kwk::layout {
                  kwk::shape { e,  3},
                   kwk::stride {s0, s1}
    }),
              true);
    s1 = 1;
    TTS_EQUAL(kwk::is_compact(kwk::layout {
                  kwk::shape { e,  3},
                   kwk::stride {s0, s1}
    }),
              false);
    s1 = 3;
    TTS_EQUAL(kwk::is_compact(kwk::layout {
                  kwk::shape { e,  3},
                   kwk::stride {s0, s1}
    }),
              false);
    s1 = 4;
    TTS_EQUAL(kwk::is_compact(kwk::layout {
                  kwk::shape { e,  3},
                   kwk::stride {s0, s1}
    }),
              false);
  }
};
