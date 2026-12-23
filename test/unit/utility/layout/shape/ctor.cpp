//==================================================================================================
/**
  KIWAKU - Shape Up Your Data - Copyright: KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
**/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

using kwk::_;

TTS_CASE("Shape : 1D mixed static/dynamic shapes")
{
  using namespace kwk::literals;
  using kwk::shape;

  shape<_> shape_d;
  shape<7> shape_s;
  shape<_> shape_di = {27};
  shape<_> shape_d7 = {7};
  auto     shape_si = shape {7_c};

  TTS_EQUAL(sizeof(shape_d), 1 * sizeof(kwk::config::size_type));
  TTS_EQUAL(sizeof(shape_s), 1UL);
  TTS_EQUAL(sizeof(shape_di), 1 * sizeof(kwk::config::size_type));
  TTS_EQUAL(sizeof(shape_si), 1UL);

  TTS_EQUAL(shape_d.ndim, 1);
  TTS_EQUAL(shape_s.ndim, 1);
  TTS_EQUAL(shape_di.ndim, 1);
  TTS_EQUAL(shape_si.ndim, 1);

  TTS_NOT_EQUAL(shape_d, shape_s);
  TTS_NOT_EQUAL(shape_d, shape_di);
  TTS_EQUAL(shape_d7, shape_s);
  TTS_EQUAL(shape_si, shape_s);

  TTS_EQUAL(shape_d.size(), 0L);
  TTS_EQUAL(shape_s.size(), 7L);
  TTS_EQUAL(shape_di.size(), 27L);
  TTS_EQUAL(shape_s.size(), shape_d7.size());
  TTS_EQUAL(shape_si.size(), 7L);
};

TTS_CASE("Shape : 2D mixed static/dynamic shapes")
{
  TTS_WHEN("Build shapes")
  {
    using shape_dd = kwk::shape<_, _>;
    using shape_ds = kwk::shape<_, 7>;
    using shape_sd = kwk::shape<7, _>;
    using shape_ss = kwk::shape<7, 5>;

    TTS_AND_THEN("Attributes of default constructed shapes")
    {
      TTS_EQUAL(sizeof(shape_dd), 2 * sizeof(kwk::config::size_type));
      TTS_EQUAL(sizeof(shape_ds), 1 * sizeof(kwk::config::size_type));
      TTS_EQUAL(sizeof(shape_sd), 1 * sizeof(kwk::config::size_type));
      TTS_EQUAL(sizeof(shape_ss), 1UL);

      TTS_EQUAL(shape_dd::ndim, 2);
      TTS_EQUAL(shape_ds::ndim, 2);
      TTS_EQUAL(shape_sd::ndim, 2);
      TTS_EQUAL(shape_ss::ndim, 2);
    }

    TTS_AND_THEN("Attributes of filled shapes")
    {
      shape_dd dd = {25, 10};
      shape_ds ds = {67, _};
      shape_sd sd = {_, 42};

      TTS_EQUAL(dd.size(), 250L);
      TTS_EQUAL(ds.size(), 469L);
      TTS_EQUAL(sd.size(), 294L);
      TTS_EQUAL(shape_ss {}.size(), 35L);
    }

    TTS_AND_THEN("Tuple-like properties")
    {
      shape_dd dd = {25, 10};
      shape_ds ds = {67, _};
      shape_sd sd = {_, 42};

      TTS_EQUAL(get<0>(dd), 25);
      TTS_EQUAL(get<1>(dd), 10);

      TTS_EQUAL(get<0>(ds), 67);
      TTS_EQUAL(get<1>(ds), 7);

      TTS_EQUAL(get<0>(sd), 7);
      TTS_EQUAL(get<1>(sd), 42);

      TTS_EQUAL(get<0>(shape_ss {}), 7);
      TTS_EQUAL(get<1>(shape_ss {}), 5);
    }
  }
};

TTS_CASE("Shape : 3D default-constructed mixed shapes")
{
  kwk::shape<_, _, _> shape_ddd;
  kwk::shape<_, _, 7> shape_dds;
  kwk::shape<_, 7, _> shape_dsd;
  kwk::shape<_, 7, 5> shape_dss;
  kwk::shape<7, _, _> shape_sdd;
  kwk::shape<7, _, 5> shape_sds;
  kwk::shape<7, 5, _> shape_ssd;
  kwk::shape<7, 5, 3> shape_sss;

  TTS_EQUAL(sizeof(shape_ddd), 3 * sizeof(kwk::config::size_type));
  TTS_EQUAL(sizeof(shape_dds), 2 * sizeof(kwk::config::size_type));
  TTS_EQUAL(sizeof(shape_dsd), 2 * sizeof(kwk::config::size_type));
  TTS_EQUAL(sizeof(shape_dss), 1 * sizeof(kwk::config::size_type));
  TTS_EQUAL(sizeof(shape_sdd), 2 * sizeof(kwk::config::size_type));
  TTS_EQUAL(sizeof(shape_sds), 1 * sizeof(kwk::config::size_type));
  TTS_EQUAL(sizeof(shape_ssd), 1 * sizeof(kwk::config::size_type));
  TTS_EQUAL(sizeof(shape_sss), 1UL);

  TTS_EQUAL(shape_ddd.ndim, 3);
  TTS_EQUAL(shape_dds.ndim, 3);
  TTS_EQUAL(shape_dsd.ndim, 3);
  TTS_EQUAL(shape_dss.ndim, 3);
  TTS_EQUAL(shape_sdd.ndim, 3);
  TTS_EQUAL(shape_sds.ndim, 3);
  TTS_EQUAL(shape_ssd.ndim, 3);
  TTS_EQUAL(shape_sss.ndim, 3);
};

TTS_CASE("Shape : 4D default-constructed mixed shapes")
{
  kwk::shape<_, _, _, _> shape_dddd;
  kwk::shape<_, _, _, 7> shape_ddds;
  kwk::shape<_, _, 7, _> shape_ddsd;
  kwk::shape<_, _, 7, 5> shape_ddss;
  kwk::shape<_, 7, _, _> shape_dsdd;
  kwk::shape<_, 7, _, 5> shape_dsds;
  kwk::shape<_, 7, 5, _> shape_dssd;
  kwk::shape<_, 7, 5, 3> shape_dsss;
  kwk::shape<9, _, _, _> shape_sddd;
  kwk::shape<9, _, _, 7> shape_sdds;
  kwk::shape<9, _, 7, _> shape_sdsd;
  kwk::shape<9, _, 7, 5> shape_sdss;
  kwk::shape<9, 7, _, _> shape_ssdd;
  kwk::shape<9, 7, _, 5> shape_ssds;
  kwk::shape<9, 7, 5, _> shape_sssd;
  kwk::shape<9, 7, 5, 3> shape_ssss;

  TTS_EQUAL(sizeof(shape_dddd), 4 * sizeof(kwk::config::size_type));
  TTS_EQUAL(sizeof(shape_ddds), 3 * sizeof(kwk::config::size_type));
  TTS_EQUAL(sizeof(shape_ddsd), 3 * sizeof(kwk::config::size_type));
  TTS_EQUAL(sizeof(shape_ddss), 2 * sizeof(kwk::config::size_type));
  TTS_EQUAL(sizeof(shape_dsdd), 3 * sizeof(kwk::config::size_type));
  TTS_EQUAL(sizeof(shape_dsds), 2 * sizeof(kwk::config::size_type));
  TTS_EQUAL(sizeof(shape_dssd), 2 * sizeof(kwk::config::size_type));
  TTS_EQUAL(sizeof(shape_dsss), 1 * sizeof(kwk::config::size_type));
  TTS_EQUAL(sizeof(shape_sddd), 3 * sizeof(kwk::config::size_type));
  TTS_EQUAL(sizeof(shape_sdds), 2 * sizeof(kwk::config::size_type));
  TTS_EQUAL(sizeof(shape_sdsd), 2 * sizeof(kwk::config::size_type));
  TTS_EQUAL(sizeof(shape_sdss), 1 * sizeof(kwk::config::size_type));
  TTS_EQUAL(sizeof(shape_ssdd), 2 * sizeof(kwk::config::size_type));
  TTS_EQUAL(sizeof(shape_ssds), 1 * sizeof(kwk::config::size_type));
  TTS_EQUAL(sizeof(shape_sssd), 1 * sizeof(kwk::config::size_type));
  TTS_EQUAL(sizeof(shape_ssss), 1UL);

  TTS_EQUAL(shape_dddd.ndim, 4);
  TTS_EQUAL(shape_ddds.ndim, 4);
  TTS_EQUAL(shape_ddsd.ndim, 4);
  TTS_EQUAL(shape_ddss.ndim, 4);
  TTS_EQUAL(shape_dsdd.ndim, 4);
  TTS_EQUAL(shape_dsds.ndim, 4);
  TTS_EQUAL(shape_dssd.ndim, 4);
  TTS_EQUAL(shape_dsss.ndim, 4);
  TTS_EQUAL(shape_sddd.ndim, 4);
  TTS_EQUAL(shape_sdds.ndim, 4);
  TTS_EQUAL(shape_sdsd.ndim, 4);
  TTS_EQUAL(shape_sdss.ndim, 4);
  TTS_EQUAL(shape_ssdd.ndim, 4);
  TTS_EQUAL(shape_ssds.ndim, 4);
  TTS_EQUAL(shape_sssd.ndim, 4);
  TTS_EQUAL(shape_ssss.ndim, 4);
};

template<int N, typename Indexes = std::make_index_sequence<N>> struct sizes;

template<int N, std::size_t... I> struct sizes<N, std::index_sequence<I...>>
{
  using types_list = tts::types<std::integral_constant<std::size_t, I + 1>...>;
};

TTS_CASE_TPL("Shape : building an nD shape from a pack of extents", sizes<10>)
<typename T>(::tts::type<T>)
{
  auto f = []<std::size_t... Idx>(std::index_sequence<Idx...> const&)
  { return kwk::shape {3 * (1 + Idx)...}; };

  auto sh = f(std::make_index_sequence<T::value> {});
  TTS_EQUAL(sh.ndim, static_cast<int>(T::value));
};

TTS_CASE("Shape : construction follows the static/dynamic mapping (soundness)")
{
  using kwk::shape;

  // A static dimension accepts a matching compile-time constant, or defers to a wildcard.
  shape<3>         sc {kwk::fixed<3>};
  shape<3>         sw {kwk::_};
  shape<kwk::_, 7> sd {67, kwk::_};
  shape<7, kwk::_> sdc {kwk::fixed<7>, 42};

  TTS_EQUAL(get<0>(sc), 3);
  TTS_EQUAL(get<0>(sw), 3); // wildcard defers to the static extent
  TTS_EQUAL(get<0>(sd), 67);
  TTS_EQUAL(get<1>(sd), 7);
  TTS_EQUAL(get<0>(sdc), 7);
  TTS_EQUAL(get<1>(sdc), 42);

  // A static dimension accepts a matching compile-time constant or a wildcard...
  kwk::constant<3> c3;
  kwk::constant<7> c7;
  kwk::constant<5> c5;
  kwk::wildcard_t  w;
  int              four = 4;

  TTS_EXPECT_COMPILES(c3, { shape<3> {c3}; });
  TTS_EXPECT_COMPILES(w, { shape<3> {w}; });
  TTS_EXPECT_COMPILES(c7, { (shape<7, kwk::_> {c7, 42}); });
  TTS_EXPECT_COMPILES(c7, { (shape<kwk::_, 7> {67, c7}); });

  // ... but a mismatched runtime scalar or a wrong constant against a STATIC dimension is not.
  TTS_EXPECT_NOT_COMPILES(four, { shape<3> {four}; });
  TTS_EXPECT_NOT_COMPILES(c5, { shape<3> {c5}; });
  TTS_EXPECT_NOT_COMPILES(four, { (shape<7, kwk::_> {four, 42}); });
  TTS_EXPECT_NOT_COMPILES(c3, { (shape<7, kwk::_> {c3, 42}); });
};

TTS_CASE("Shape : a nested shape is indexed up to its rank")
{
  auto s = kwk::shape {
      2, kwk::shape {3, 4}
  };

  TTS_EXPECT_COMPILES(s, { s[ kumi::index<1> ]; });
  TTS_EXPECT_NOT_COMPILES(s, { s[ kumi::index<2> ]; });
};

TTS_CASE("The partial constructor of kwk::shape checks each argument against its static extent")
{
  using kwk::shape;

  kwk::constant<3> c3;
  kwk::constant<4> c4;
  int              five = 5;

  shape<3, kwk::_> s {c3};
  TTS_EQUAL(get<0>(s), 3);
  TTS_EQUAL(get<1>(s), 0);

  shape<kwk::_, 7> d {67};
  TTS_EQUAL(get<0>(d), 67);
  TTS_EQUAL(get<1>(d), 7);

  shape<kwk::_, shape<kwk::_, kwk::_> {}> n {5};
  TTS_EQUAL(get<0>(n), 5);
  TTS_EQUAL(get<1>(n), (shape<kwk::_, kwk::_> {0, 0}));

  TTS_EXPECT_NOT_COMPILES(five, { (shape<3, 4> {five}); });
  TTS_EXPECT_NOT_COMPILES(five, { (shape<3, kwk::_> {five}); });
  TTS_EXPECT_NOT_COMPILES(c4, { (shape<3, kwk::_> {c4}); });
};

TTS_CASE("kwk::shape assigns a shape of another type entry by entry")
{
  using namespace kwk::literals;

  kwk::shape<kwk::_, kwk::_> a {2, 3};
  kwk::shape<4, kwk::_>      b {4_c, 5};

  a = b;
  TTS_EQUAL(get<0>(a), 4);
  TTS_EQUAL(get<1>(a), 5);
  TTS_EXPECT_NOT_COMPILES(a, b, { b = a; });
};
