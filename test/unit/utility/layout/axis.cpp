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
// The single AXIS : a pure, type-level descriptor of one mode of a space's arrangement. An axis
// is named by an ID — an integer (an *indexed* axis, `along<N>` / the implicit `implicit<N>`) or
// a string literal (a *named* axis, `axis<"height">`) — and carries the element type it looks at
// (`Element`) as its static byte facts. The field axis is recognised by its ID (`field_id`), not
// by its position. The axis is a type : it holds no runtime state, and `Element = void` marks a
// descriptor that does not yet name its element (the pre-made `along` / `axis` / `field`
// constants).
//==================================================================================================

TTS_CASE("Axis : indexed axes are named by an integer id")
{
  using namespace kwk;

  using A0 = __::axis_<0, int>;
  using A1 = __::axis_<1, int>;
  TTS_CONSTEXPR_EQUAL((A0::is_indexed), true);
  TTS_CONSTEXPR_EQUAL((A0::is_named), false);
  TTS_TYPE_IS((typename A0::id_type), (std::int32_t));
  TTS_CONSTEXPR_EQUAL((A1::is_indexed), true);

  // The `along<N>` pre-mades are the explicit indexed axes, with an unnamed (void) element :
  // the type IS the id (no runtime state to read off).
  using along0_t = std::remove_cv_t<decltype(along<0>)>;
  using along2_t = std::remove_cv_t<decltype(along<2>)>;
  TTS_TYPE_IS((along0_t), (__::axis_<0>));
  TTS_TYPE_IS((along2_t), (__::axis_<2>));
};

TTS_CASE("Axis : implicit axes are the negative indexed ids")
{
  using namespace kwk;

  using A = __::axis_<-1, double>;
  TTS_CONSTEXPR_EQUAL((A::is_indexed), true);
  TTS_CONSTEXPR_EQUAL((A::is_named), false);

  // `implicit<N>` is the axis with id `-N-1` : the first implicit axis has id -1 (the type IS
  // the negative id).
  using im0_t = std::remove_cv_t<decltype(implicit<0>)>;
  using im1_t = std::remove_cv_t<decltype(implicit<1>)>;
  TTS_TYPE_IS((im0_t), (__::axis_<-1>));
  TTS_TYPE_IS((im1_t), (__::axis_<-2>));
};

TTS_CASE("Axis : named axes are keyed by a string-literal id")
{
  using namespace kwk;

  using A = __::axis_<kumi::str {"height"}, float>;
  TTS_CONSTEXPR_EQUAL((A::is_named), true);
  TTS_CONSTEXPR_EQUAL((A::is_indexed), false);

  // The `axis<ID>` pre-mades are named axes with an unnamed (void) element.
  using ax_w_t = std::remove_cv_t<decltype(axis<kumi::str {"width"}>)>;
  TTS_TYPE_IS((ax_w_t), (__::axis_<kumi::str {"width"}>));

  // The predefined named axes.
  TTS_TYPE_IS((std::remove_cv_t<decltype(height)>), (__::axis_<kumi::str {"height"}>));
  TTS_TYPE_IS((std::remove_cv_t<decltype(width)>), (__::axis_<kumi::str {"width"}>));
  TTS_TYPE_IS((std::remove_cv_t<decltype(depth)>), (__::axis_<kumi::str {"depth"}>));
  TTS_TYPE_IS((std::remove_cv_t<decltype(channel)>), (__::axis_<kumi::str {"channel"}>));
};

TTS_CASE("Axis : the field axis is recognised by its id, wherever it sits")
{
  using namespace kwk;

  using field_t = std::remove_cv_t<decltype(field)>;
  TTS_TYPE_IS((field_t), (__::axis_<__::field_id>));
  TTS_CONSTEXPR_EQUAL((field_t::is_named), true);
  TTS_CONSTEXPR_EQUAL((field_t::is_field), true);

  // Any other named axis is NOT the field axis — the comparison is on the id's value.
  TTS_CONSTEXPR_EQUAL((__::axis_<kumi::str {"channel"}, int>::is_field), false);
  // An indexed axis is never the field axis (the int-vs-str comparison is not even formed).
  TTS_CONSTEXPR_EQUAL((__::axis_<0, int>::is_field), false);

  // The field id is the record axis' own name.
  TTS_EQUAL(__::field_id, kumi::str {"field"});
};

TTS_CASE("Axis : the element it looks at is its static byte fact")
{
  using namespace kwk;

  TTS_EQUAL((__::axis_<0, int>::element_size), (std::size_t {sizeof(int)}));
  TTS_EQUAL((__::axis_<1, double>::element_size), (std::size_t {8}));

  // A product element names its own footprint.
  using K = kumi::tuple<int, long>;
  TTS_EQUAL((__::axis_<0, K>::element_size), (std::size_t {sizeof(K)}));
  TTS_TYPE_IS((typename __::axis_<0, K>::element_type), (K));

  // An unnamed (void) element reports no byte fact : the pre-made descriptors name no element.
  TTS_EQUAL((__::axis_<0>::element_size), (std::size_t {0}));
};

TTS_CASE("Axis : identity is the id — the element it looks at does not change it")
{
  using namespace kwk;

  __::axis_<0, int>                    a0i {};
  __::axis_<0, double>                 a0d {};
  __::axis_<1, int>                    a1i {};
  __::axis_<kumi::str {"height"}, int> h {};
  __::axis_<__::field_id>              f {};

  TTS_EXPECT(a0i == a0d); // same id, different element : the same axis
  TTS_EXPECT((a0i == __::axis_<0, int> {}));
  TTS_EXPECT(a0i != a1i); // different indexed id
  TTS_EXPECT(a0i != h);   // indexed id vs named id : never equal (different id TYPES)
  TTS_EXPECT(a0i != f);
  TTS_EXPECT((h == __::axis_<kumi::str {"height"}, double> {}));
  TTS_EXPECT((h != __::axis_<kumi::str {"width"}, int> {}));
  TTS_EXPECT(f == kwk::field);
};

TTS_CASE("Axis : display — along / implicit / named, with the element's size when named")
{
  using namespace kwk;

  std::ostringstream os;
  os << __::axis_<2, int> {};
  TTS_EQUAL(os.str(), std::string {"along<2> (4B)"});

  os = std::ostringstream {};
  os << __::axis_<-1, int> {};
  TTS_EQUAL(os.str(), std::string {"implicit<0> (4B)"});

  os = std::ostringstream {};
  os << __::axis_<kumi::str {"height"}, double> {};
  TTS_EQUAL(os.str(), std::string {"'height' (8B)"}); // kumi::str prints quoted

  // An unnamed descriptor (void element) prints the id alone.
  os = std::ostringstream {};
  os << kwk::along<1>;
  TTS_EQUAL(os.str(), std::string {"along<1>"});

  os = std::ostringstream {};
  os << kwk::field;
  TTS_EQUAL(os.str(), std::string {"'field'"}); // kumi::str prints quoted
};

TTS_CASE("Axis : the axes tuple carries the field axis by identity")
{
  using namespace kwk;

  // A three-axis arrangement with the field penultimate (the AoSoA slot) : the field is found by
  // its id at slot 1, the spatial axes are re-indexed around it.
  using A = __::axes_t<__::axis_<0, int>, __::axis_<__::field_id, int>, __::axis_<1, int>>;
  TTS_EQUAL(A::naxes, std::size_t {3});
  TTS_CONSTEXPR_EQUAL((A::field_pos < A::naxes), true); // the list carries a field axis
  TTS_EQUAL(A::field_pos, std::size_t {1});
  TTS_CONSTEXPR_EQUAL((A::blocked<shape<2, 4>>()), true); // the penultimate slot blocks the run
};
