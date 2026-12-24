//==================================================================================================
/**
  KIWAKU - Shape Up Your Data - Copyright: KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
**/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

#include <iterator>
#include <ranges>

using kwk::_;

TTS_CASE("Slicer : slice arithmetic keeps the dynamic information")
{
  auto shp1 = kwk::shape {7};
  auto shp2 = kwk::shape {7, 3};
  auto shp3 = kwk::shape {7, 3, 5};
  auto shp4 = kwk::shape {7, 3, 5, 2};
  auto shp7 = kwk::shape {7, 3, 5, 2, 6, 8, 4};

  auto sl1  = kwk::slicer {0, 17, 1};
  auto sl2  = kwk::slicer {2, 3, 1};
  auto sl3  = kwk::to_slicer(44);
  auto sl4  = kwk::to_slicer(_);
  auto sl5  = kwk::slicer {1, 5, _};
  auto sl6  = kwk::slicer {_, _, 2};
  auto sl7  = kwk::slicer {_, 3, _};

  TTS_EQUAL(sizeof(sl1), (3 * sizeof(int)));
  TTS_EQUAL(sizeof(sl2), (3 * sizeof(int)));
  TTS_EQUAL(sizeof(sl3), (2 * sizeof(kwk::config::index_type)));
  TTS_EQUAL(sizeof(sl4), sizeof(kwk::_));
  TTS_EQUAL(sizeof(sl5), (2 * sizeof(int)));
  TTS_EQUAL(sizeof(sl6), (sizeof(int)));
  TTS_EQUAL(sizeof(sl7), (sizeof(int)));

  auto res1 = kwk::reshape(shp1, sl1);
  auto res2 = kwk::reshape(shp2, sl1, sl2);
  auto res3 = kwk::reshape(shp3, sl1, sl2, sl3);
  auto res4 = kwk::reshape(shp4, sl1, sl2, sl3, sl4);
  auto res7 = kwk::reshape(shp7, sl1, sl2, sl3, sl4, sl5, sl6, sl7);

  TTS_EQUAL(res1, (kwk::shape {7}));
  TTS_EQUAL(res2, (kwk::shape {7, 1}));
  TTS_EQUAL(res3, (kwk::shape {7, 1, 0}));
  TTS_EQUAL(res4, (kwk::shape {7, 1, 0, 2}));
  TTS_EQUAL(res7, (kwk::shape {7, 1, 0, 2, 4, 4, 3}));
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
    auto sl2  = kwk::slicer {2_c, 3_c, 1_c};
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

      TTS_EQUAL(res1, (kwk::shape {7_c}));
      TTS_EQUAL(res2, (kwk::shape {7_c, 1_c}));
      TTS_EQUAL(res3, (kwk::shape {7_c, 1_c, 0_c}));
      TTS_EQUAL(res4, (kwk::shape {7_c, 1_c, 0_c, 2_c}));
      TTS_TYPE_IS(decltype(res7), decltype(kwk::shape {7_c, 1_c, 0_c, 2_c, 4_c, 4_c, 3_c}));
    }

    TTS_AND_THEN("- Check restride ")
    {
      auto res1 = kwk::restride(str1, sl1);
      auto res2 = kwk::restride(str2, sl1, sl2);
      auto res3 = kwk::restride(str3, sl1, sl2, sl3);
      auto res4 = kwk::restride(str4, sl1, sl2, sl3, sl4);
      auto res7 = kwk::restride(str7, sl1, sl2, sl3, sl4, sl5, sl6, sl7);

      TTS_EQUAL(res1, (kwk::stride {1_c}));
      TTS_EQUAL(res2, (kwk::stride {3_c, 1_c}));
      TTS_EQUAL(res3, (kwk::stride {15_c, 5_c, 1_c}));
      TTS_EQUAL(res4, (kwk::stride {30_c, 10_c, 2_c, 1_c}));
      TTS_EQUAL(res7, (kwk::stride {5760_c, 1920_c, 384_c, 192_c, 32_c, 8_c, 1_c}));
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
      TTS_EQUAL(res3, (kumi::tuple {0_c, 2_c, 0_c}));
      TTS_EQUAL(res4, (kumi::tuple {0_c, 2_c, 0_c, 0_c}));
      TTS_EQUAL(res7, (kumi::tuple {0_c, 2_c, 0_c, 0_c, 1_c, 0_c, 0_c}));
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

  auto sl2  = kwk::slicer {1_c, 5_c, 2_c}; // step 2 strides the leaf, and the group passes through
  auto sl3  = kwk::slicer {0_c, 5_c, 3_c}; // step 3 strides the leaf, and the group passes through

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

  auto res3 = kwk::restride(strd, sl3, sl3);
  TTS_TYPE_IS((std::remove_cvref_t<decltype(res3)>),
              (decltype(kwk::stride {
                  kwk::stride {10_c, 2_c},
                   15_c
  })));
  TTS_EQUAL(res3,
            (kwk::stride {
                kwk::stride {10_c, 2_c},
                 15_c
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

  TTS_EQUAL(sizeof(sl1), (2 * sizeof(kwk::config::index_type)));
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

  TTS_CONSTEXPR_EQUAL(kwk::__::canonical_slicer_v<decltype(kwk::slicer {kwk::_, kwk::_, kwk::_})>,
                      true);
  TTS_CONSTEXPR_EQUAL(kwk::__::canonical_slicer_v<decltype(kwk::to_slicer(_))>, true);
  TTS_CONSTEXPR_EQUAL(kwk::__::canonical_slicer_v<decltype(kwk::slicer {0_c, kwk::end, 1_c})>,
                      true);

  // Near-misses : a runtime start, a strided step, a displaced start, and a non-slicer.
  TTS_CONSTEXPR_EQUAL(kwk::__::canonical_slicer_v<decltype(kwk::slicer {0, kwk::end, 1_c})>, false);
  TTS_CONSTEXPR_EQUAL(kwk::__::canonical_slicer_v<decltype(kwk::slicer {0_c, kwk::end, 2_c})>,
                      false);
  TTS_CONSTEXPR_EQUAL(kwk::__::canonical_slicer_v<decltype(kwk::slicer {1_c, kwk::end, 1_c})>,
                      false);
  TTS_CONSTEXPR_EQUAL(kwk::__::canonical_slicer_v<int>, false);
};

TTS_CASE("Slicer : a negative step goes down from the start to the stop")
{
  using namespace kwk::literals;
  auto shp = kwk::shape {7}; // a runtime extent : slices resolve through the runtime path

  TTS_EQUAL(kwk::reshape(shp, kwk::slicer {6, 2, -1_c}), (kwk::shape {4}));
  TTS_EQUAL(kwk::reshape(shp, kwk::slicer {6, 2, -1}), (kwk::shape {4}));
  TTS_EQUAL(kwk::reshape(shp, kwk::slicer {2, 7, -1_c}), (kwk::shape {0}));
  TTS_EQUAL(kwk::reshape(shp, kwk::slicer {2, 7, -1}), (kwk::shape {0}));

  TTS_EQUAL(kwk::reshape(shp, kwk::slicer {2, _, -1_c}), (kwk::shape {3}));
  TTS_EQUAL(kwk::reshape(shp, kwk::slicer {_, 2, -1}), (kwk::shape {4}));
  TTS_EQUAL(kwk::origin(shp, kwk::slicer {_, 2, -1}), (kumi::tuple {6}));
  TTS_EQUAL(kwk::reshape(shp, kwk::every(-3)), (kwk::shape {3}));
  TTS_EQUAL(kwk::origin(shp, kwk::every(-3)), (kumi::tuple {6}));
};

TTS_CASE("Slicer : the indices of a slicer are exact past the 32-bit domain")
{
  auto const check = [](auto slc, std::int64_t first, std::int64_t last, std::int64_t count)
  {
    TTS_EQUAL(*slc.begin(), first);
    TTS_EQUAL(*(slc.end() - 1), last);
    TTS_EQUAL(slc.end() - slc.begin(), count);
  };

  auto const outer = kwk::slicer {1L, 2147483648L, kwk::fixed<1>};
  check(outer, 1L, 2147483647L, 2147483647L);
  check(outer[ kwk::slicer {0, 3, kwk::fixed<1>} ], 1L, 3L, 3L);
  check(outer[ kwk::last(2) ], 2147483646L, 2147483647L, 2L);
  check(kwk::slicer {0, -4294967296L, -1}[ kwk::last(1) ], -4294967295L, -4294967295L, 1L);
};

TTS_CASE("Slicer : an unsigned bound past the signed domain is clamped to the extent")
{
  auto const shp = kwk::shape {7};
  TTS_EQUAL(kwk::reshape(shp, kwk::slicer {2, static_cast<std::size_t>(-1), 1}), (kwk::shape {5}));
  TTS_EQUAL(kwk::reshape(shp, kwk::slicer {kwk::end - 3u, kwk::end, 1}), (kwk::shape {3}));
  TTS_EQUAL(kwk::reshape(shp, kwk::drop_last(std::size_t {2})), (kwk::shape {5}));
};

TTS_CASE("Slicer : the stride of a slice past 2^32 is exact")
{
  using namespace kwk::literals;

  TTS_EQUAL(kwk::slice_stride(110000_c, kwk::slicer {0, kwk::end, 40000}), 4400000000LL);
  TTS_EQUAL(kwk::slice_stride(65536_c, kwk::slicer {2, -1, -1}), -65536LL);
};

TTS_CASE("Slicer iterators compare equal in both orders")
{
  auto const up   = kwk::slicer {0, 5, 1};
  auto const down = kwk::slicer {4, -1, -1};

  TTS_EXPECT(up.begin() != up.end());
  TTS_EXPECT(up.end() != up.begin());
  TTS_EXPECT(up.begin() + 5 == up.end());
  TTS_EXPECT(up.end() == up.begin() + 5);
  TTS_EXPECT(down.begin() != down.end());
  TTS_EXPECT(down.end() != down.begin());
};

TTS_CASE("Slicer iterators are ordered in the direction of the step")
{
  auto const up   = kwk::slicer {0, 7, 2};
  auto const down = kwk::slicer {6, 0, -2};

  TTS_EXPECT(up.begin() < up.end());
  TTS_EXPECT(down.begin() < down.end());
  TTS_EXPECT(down.end() > down.begin() + 1);
  TTS_EQUAL(down.end() - down.begin(), 3);
};

TTS_CASE("std::ranges::distance counts a slicer's indices")
{
  using it_t = decltype(kwk::slicer {0, 7, 2}.begin());
  TTS_CONSTEXPR_EXPECT(std::random_access_iterator<it_t>);
  TTS_EQUAL(std::ranges::distance(kwk::slicer {0, 7, 2}), 4);
  TTS_EQUAL(std::ranges::distance(kwk::slicer {6, 0, -2}), 3);
  TTS_EQUAL(std::ranges::distance(kwk::slicer {0, 6, 4}), 2);
};
