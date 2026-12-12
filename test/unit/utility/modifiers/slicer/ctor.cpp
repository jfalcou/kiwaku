//==================================================================================================
/**
  KIWAKU - Shape Up Your Data - Copyright: KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
**/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

using kwk::_;

TTS_CASE("Slicer : slice arithmetic keeps the dynamic information")
{
  auto shp1 = kwk::shape {7};
  auto shp2 = kwk::shape {7, 3};
  auto shp3 = kwk::shape {7, 3, 5};
  auto shp4 = kwk::shape {7, 3, 5, 2};
  auto shp7 = kwk::shape {7, 3, 5, 2, 6, 8, 4};

  auto sl1  = kwk::slicer {0, 17, 1};
  auto sl2  = kwk::slicer {2, 3, 0};
  auto sl3  = kwk::to_slicer(44);
  auto sl4  = kwk::to_slicer(_);
  auto sl5  = kwk::slicer {1, 5, _};
  auto sl6  = kwk::slicer {_, _, 2};
  auto sl7  = kwk::slicer {_, 3, _};

  TTS_EQUAL(sizeof(sl1), (3 * sizeof(int)));
  TTS_EQUAL(sizeof(sl2), (3 * sizeof(int)));
  TTS_EQUAL(sizeof(sl3), (2 * sizeof(int)));
  TTS_EQUAL(sizeof(sl4), sizeof(kwk::_));
  TTS_EQUAL(sizeof(sl5), (2 * sizeof(int)));
  TTS_EQUAL(sizeof(sl6), (sizeof(int)));
  TTS_EQUAL(sizeof(sl7), (sizeof(int)));

  auto res1 = kwk::reshape(shp1, sl1);
  auto res2 = kwk::reshape(shp2, sl1, sl2);
  auto res3 = kwk::reshape(shp3, sl1, sl2, sl3);
  auto res4 = kwk::reshape(shp4, sl1, sl2, sl3, sl4);
  auto res7 = kwk::reshape(shp7, sl1, sl2, sl3, sl4, sl5, sl6, sl7);

  TTS_EQUAL(res1, (kwk::shape {17}));
  TTS_EQUAL(res2, (kwk::shape {17, 0}));
  TTS_EQUAL(res3, (kwk::shape {17, 0, 1}));
  TTS_EQUAL(res4, (kwk::shape {17, 0, 1, 2}));
  TTS_EQUAL(res7, (kwk::shape {17, 0, 1, 2, 4, 4, 3}));
};

TTS_CASE("Slicer : a slice reshapes, re-strides and shifts the origin of a shape")
{
  TTS_WHEN("- Initialize static shape and slicers")
  {
    using namespace kwk::literals;
    auto shp1 = kwk::shape {7_c};
    auto shp2 = kwk::shape {7_c, 3_c};
    auto shp3 = kwk::shape {7_c, 3_c, 5_c};
    auto shp4 = kwk::shape {7_c, 3_c, 5_c, 2_c};
    auto shp7 = kwk::shape {7_c, 3_c, 5_c, 2_c, 6_c, 8_c, 4_c};

    auto str1 = kwk::stride {1_c};
    auto str2 = kwk::stride {3_c, 1_c};
    auto str3 = kwk::stride {15_c, 5_c, 1_c};
    auto str4 = kwk::stride {30_c, 10_c, 2_c, 1_c};
    auto str7 = kwk::stride {5760_c, 1920_c, 384_c, 192_c, 32_c, 4_c, 1_c};

    auto sl1  = kwk::slicer {0_c, 17_c, 1_c};
    auto sl2  = kwk::slicer {2_c, 3_c, 0_c};
    auto sl3  = kwk::to_slicer(44_c);
    auto sl4  = kwk::to_slicer(_);
    auto sl5  = kwk::slicer {1_c, 5_c, _};
    auto sl6  = kwk::slicer {_, _, 2_c};
    auto sl7  = kwk::slicer {_, 3_c, _};

    TTS_AND_THEN("- Check EBO")
    {
      TTS_EQUAL(sizeof(sl1), 1UL);
      TTS_EQUAL(sizeof(sl2), 1UL);
      TTS_EQUAL(sizeof(sl3), 1UL);
      TTS_EQUAL(sizeof(sl4), sizeof(kwk::_));
      TTS_EQUAL(sizeof(sl5), sizeof(kwk::_));
      TTS_EQUAL(sizeof(sl6), sizeof(kwk::_));
      TTS_EQUAL(sizeof(sl7), sizeof(kwk::_));
    }

    TTS_AND_THEN("- Check reshape ")
    {
      auto res1 = kwk::reshape(shp1, sl1);
      auto res2 = kwk::reshape(shp2, sl1, sl2);
      auto res3 = kwk::reshape(shp3, sl1, sl2, sl3);
      auto res4 = kwk::reshape(shp4, sl1, sl2, sl3, sl4);
      auto res7 = kwk::reshape(shp7, sl1, sl2, sl3, sl4, sl5, sl6, sl7);

      TTS_EQUAL(res1, (kwk::shape {17_c}));
      TTS_EQUAL(res2, (kwk::shape {17_c, 0_c}));
      TTS_EQUAL(res3, (kwk::shape {17_c, 0_c, 1_c}));
      TTS_EQUAL(res4, (kwk::shape {17_c, 0_c, 1_c, 2_c}));
      TTS_EQUAL(res7, (kwk::shape {17_c, 0_c, 1_c, 2_c, 4_c, 4_c, 3_c}));
    }

    TTS_AND_THEN("- Check restride ")
    {
      auto res1 = kwk::restride(str1, sl1);
      auto res2 = kwk::restride(str2, sl1, sl2);
      auto res3 = kwk::restride(str3, sl1, sl2, sl3);
      auto res4 = kwk::restride(str4, sl1, sl2, sl3, sl4);
      auto res7 = kwk::restride(str7, sl1, sl2, sl3, sl4, sl5, sl6, sl7);

      TTS_EQUAL(res1, (kwk::stride {1_c}));
      TTS_EQUAL(res2, (kwk::stride {3_c, 0_c}));
      TTS_EQUAL(res3, (kwk::stride {15_c, 0_c, 1_c}));
      TTS_EQUAL(res4, (kwk::stride {30_c, 0_c, 2_c, 1_c}));
      TTS_EQUAL(res7, (kwk::stride {5760_c, 0_c, 384_c, 192_c, 32_c, 8_c, 1_c}));
    }

    TTS_AND_THEN("- Check origin")
    {
      auto res1 = kwk::origin(shp1, sl1);
      auto res2 = kwk::origin(shp2, sl1, sl2);
      auto res3 = kwk::origin(shp3, sl1, sl2, sl3);
      auto res4 = kwk::origin(shp4, sl1, sl2, sl3, sl4);
      auto res7 = kwk::origin(shp7, sl1, sl2, sl3, sl4, sl5, sl6, sl7);

      TTS_EQUAL(res1, (kumi::tuple {0_c}));
      TTS_EQUAL(res2, (kumi::tuple {0_c, 2_c}));
      TTS_EQUAL(res3, (kumi::tuple {0_c, 2_c, 44_c}));
      TTS_EQUAL(res4, (kumi::tuple {0_c, 2_c, 44_c, 0}));
      TTS_EQUAL(res7, (kumi::tuple {0_c, 2_c, 44_c, 0, 1_c, 0, 0}));
    }
  }
};

TTS_CASE("Slicer : restriding a nested stride passes the group member through, strides the leaf")
{
  using namespace kwk::literals;
  auto strd = kwk::stride {
      kwk::stride {10_c, 2_c},
       5_c
  }; // a group axis, then a leaf axis

  auto sl2 = kwk::slicer {1_c, 5_c, 2_c}; // step 2 strides the leaf ; the group passes through
  auto sl0 = kwk::slicer {2_c, 3_c, 0_c}; // step 0 zeroes the leaf ; the group still passes through

  auto res2 = kwk::restride(strd, sl2, sl2);
  TTS_TYPE_IS((std::remove_cvref_t<decltype(res2)>),
              (decltype(kwk::stride {
                  kwk::stride {10_c, 2_c},
                   10_c
  })));
  TTS_EQUAL(res2,
            (kwk::stride {
                kwk::stride {10_c, 2_c},
                 10_c
  }));

  auto res0 = kwk::restride(strd, sl0, sl0);
  TTS_TYPE_IS((std::remove_cvref_t<decltype(res0)>),
              (decltype(kwk::stride {
                  kwk::stride {10_c, 2_c},
                   0_c
  })));
  TTS_EQUAL(res0,
            (kwk::stride {
                kwk::stride {10_c, 2_c},
                 0_c
  }));
};

TTS_CASE("Slicer : the named slicers (at, every, first, last, drop, between) reshape a shape")
{
  auto shp1 = kwk::shape {7};

  auto sl1  = kwk::at(4);
  auto sl2  = kwk::every(3);
  auto sl3  = kwk::first(5);
  auto sl4  = kwk::last(2);
  auto sl5  = kwk::drop_last(3);
  auto sl6  = kwk::drop_first(4);
  auto sl7  = kwk::between(2, 5);

  TTS_EQUAL(sizeof(sl1), (2 * sizeof(int)));
  TTS_EQUAL(sizeof(sl2), (sizeof(int)));
  TTS_EQUAL(sizeof(sl3), (sizeof(int)));
  TTS_EQUAL(sizeof(sl4), (sizeof(int)));
  TTS_EQUAL(sizeof(sl5), (sizeof(int)));
  TTS_EQUAL(sizeof(sl6), (sizeof(int)));
  TTS_EQUAL(sizeof(sl7), (2 * sizeof(int)));

  auto res1 = kwk::reshape(shp1, sl1);
  auto res2 = kwk::reshape(shp1, sl2);
  auto res3 = kwk::reshape(shp1, sl3);
  auto res4 = kwk::reshape(shp1, sl4);
  auto res5 = kwk::reshape(shp1, sl5);
  auto res6 = kwk::reshape(shp1, sl6);
  auto res7 = kwk::reshape(shp1, sl7);

  TTS_EQUAL(res1, (kwk::shape {1}));
  TTS_EQUAL(res2, (kwk::shape {3}));
  TTS_EQUAL(res3, (kwk::shape {5}));
  TTS_EQUAL(res4, (kwk::shape {2}));
  TTS_EQUAL(res5, (kwk::shape {4}));
  TTS_EQUAL(res6, (kwk::shape {3}));
  TTS_EQUAL(res7, (kwk::shape {3}));
};

TTS_CASE("Slicer : canonical_slicer_v identifies the whole-axis spelling by type")
{
  using namespace kwk::literals;

  // The canonical whole-axis spelling : the wildcard CTAD, whose stop is `decltype(kwk::end)`.
  TTS_CONSTEXPR_EQUAL(kwk::__::canonical_slicer_v<decltype(kwk::slicer {kwk::_, kwk::_, kwk::_})>,
                      true);

  // Near-misses : a runtime start, a strided step, a displaced start, and a non-slicer.
  TTS_CONSTEXPR_EQUAL(kwk::__::canonical_slicer_v<decltype(kwk::slicer {0, kwk::end, 1_c})>, false);
  TTS_CONSTEXPR_EQUAL(kwk::__::canonical_slicer_v<decltype(kwk::slicer {0_c, kwk::end, 2_c})>,
                      false);
  TTS_CONSTEXPR_EQUAL(kwk::__::canonical_slicer_v<decltype(kwk::slicer {1_c, kwk::end, 1_c})>,
                      false);
  // The literal spelling selects the same range but is a different type : `0_c` carries a
  // uint64_t constant, the guide's `constant<0>` an int.
  TTS_CONSTEXPR_EQUAL(kwk::__::canonical_slicer_v<decltype(kwk::slicer {0_c, kwk::end, 1_c})>,
                      false);
  TTS_CONSTEXPR_EQUAL(kwk::__::canonical_slicer_v<int>, false);
};

TTS_CASE("Slicer : a negative constant step sizes a run like its plain spelling")
{
  using namespace kwk::literals;
  auto shp    = kwk::shape {7}; // a runtime extent : slices resolve through the runtime path

  auto rev1_c = kwk::reshape(shp, kwk::slicer {0, 7, -1_c});
  auto rev1_i = kwk::reshape(shp, kwk::slicer {0, 7, -1});
  auto rev2_c = kwk::reshape(shp, kwk::slicer {2, 7, -1_c});
  auto rev2_i = kwk::reshape(shp, kwk::slicer {2, 7, -1});

  TTS_EQUAL(rev1_c, rev1_i);
  TTS_EQUAL(rev1_c, (kwk::shape {1}));
  TTS_EQUAL(rev2_c, rev2_i);
  TTS_EQUAL(rev2_c, (kwk::shape {3}));
};

TTS_CASE("Slicer : composition carries a base-anchored stop in the 64-bit domain")
{// A base-anchored stop clamps its one-past span in the 64-bit signed domain.
 {auto outer = kwk::slicer {1, 10, kwk::fixed<1>};
auto sub = outer[ kwk::slicer {0, 3, kwk::fixed<1>} ];
TTS_EQUAL(sub.start(), 1L);
TTS_EQUAL(sub.stop(), 4L);
auto all = outer[ kwk::end ];
TTS_EQUAL(all.start(), 1L);
TTS_EQUAL(all.stop(), 10L);
}

{
  auto outer = kwk::slicer {1L, 2147483648L, kwk::fixed<1>};
  auto sub   = outer[ kwk::slicer {0, 3, kwk::fixed<1>} ];
  TTS_EQUAL(sub.start(), 1L);
  TTS_EQUAL(sub.stop(), 4L);
  auto all = outer[ kwk::end ];
  TTS_EQUAL(all.start(), 1L);
  TTS_EQUAL(all.stop(), 2147483648L);
}
}
;

TTS_CASE("Slicer : the stride of a slice past 2^32 is exact")
{
  using namespace kwk::literals;

  TTS_EQUAL(kwk::slice_stride(110000_c, kwk::slicer {0, kwk::end, 40000}), 4400000000LL);
  TTS_EQUAL(kwk::slice_stride(65536_c, kwk::slicer {2, -1, -1}), -65536LL);
};
