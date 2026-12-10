//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>
#include <kumi/tuple.hpp>
#include <sstream>

//==================================================================================================
// An axis : a type-level descriptor naming an ID.
//==================================================================================================

TTS_CASE("Axis : indexed axes are named by an integer id")
{
  using namespace kwk;

  using A0 = __::axis_<0>;
  using A1 = __::axis_<1>;
  TTS_CONSTEXPR_EQUAL((A0::is_indexed), true);
  TTS_CONSTEXPR_EQUAL((A0::is_named), false);
  TTS_TYPE_IS((typename A0::id_type), (std::int32_t));
  TTS_CONSTEXPR_EQUAL((A1::is_indexed), true);

  using along0_t = std::remove_cv_t<decltype(along<0>)>;
  using along2_t = std::remove_cv_t<decltype(along<2>)>;
  TTS_TYPE_IS((along0_t), (__::axis_<0>));
  TTS_TYPE_IS((along2_t), (__::axis_<2>));
};

TTS_CASE("Axis : implicit axes are the negative indexed ids")
{
  using namespace kwk;

  using A = __::axis_<-1>;
  TTS_CONSTEXPR_EQUAL((A::is_indexed), true);
  TTS_CONSTEXPR_EQUAL((A::is_named), false);

  using im0_t = std::remove_cv_t<decltype(implicit<0>)>;
  using im1_t = std::remove_cv_t<decltype(implicit<1>)>;
  TTS_TYPE_IS((im0_t), (__::axis_<-1>));
  TTS_TYPE_IS((im1_t), (__::axis_<-2>));
};

TTS_CASE("Axis : named axes are keyed by a string-literal id")
{
  using namespace kwk;

  using A = __::axis_<kumi::str {"height"}>;
  TTS_CONSTEXPR_EQUAL((A::is_named), true);
  TTS_CONSTEXPR_EQUAL((A::is_indexed), false);

  using ax_w_t = std::remove_cv_t<decltype(axis<kumi::str {"width"}>)>;
  TTS_TYPE_IS((ax_w_t), (__::axis_<kumi::str {"width"}>));

  TTS_TYPE_IS((std::remove_cv_t<decltype(height)>), (__::axis_<kumi::str {"height"}>));
  TTS_TYPE_IS((std::remove_cv_t<decltype(width)>), (__::axis_<kumi::str {"width"}>));
  TTS_TYPE_IS((std::remove_cv_t<decltype(depth)>), (__::axis_<kumi::str {"depth"}>));
  TTS_TYPE_IS((std::remove_cv_t<decltype(channel)>), (__::axis_<kumi::str {"channel"}>));
};

TTS_CASE("Axis : identity is the id")
{
  using namespace kwk;

  __::axis_<0>                    a0 {};
  __::axis_<1>                    a1 {};
  __::axis_<kumi::str {"height"}> h {};

  TTS_EXPECT((a0 == __::axis_<0> {}));
  TTS_EXPECT(a0 != a1); // different indexed id
  TTS_EXPECT(a0 != h);  // indexed id vs named id : never equal (different id TYPES)
  TTS_EXPECT((h == __::axis_<kumi::str {"height"}> {}));
  TTS_EXPECT((h != __::axis_<kumi::str {"width"}> {}));
};

TTS_CASE("Axis : display — along / implicit / named")
{
  using namespace kwk;

  std::ostringstream os;
  os << __::axis_<2> {};
  TTS_EQUAL(os.str(), std::string {"along<2>"});

  os = std::ostringstream {};
  os << __::axis_<-1> {};
  TTS_EQUAL(os.str(), std::string {"implicit<0>"});

  os = std::ostringstream {};
  os << __::axis_<kumi::str {"height"}> {};
  TTS_EQUAL(os.str(), std::string {"'height'"}); // kumi::str prints quoted

  os = std::ostringstream {};
  os << kwk::along<1>;
  TTS_EQUAL(os.str(), std::string {"along<1>"});
};
