//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

TTS_CASE("Kind : the predefined settings select their element types")
{
  TTS_TYPE_IS(decltype(kwk::real32)::element_type, float);
  TTS_TYPE_IS(decltype(kwk::real64)::element_type, double);
  TTS_TYPE_IS(decltype(kwk::int8)::element_type, std::int8_t);
  TTS_TYPE_IS(decltype(kwk::int16)::element_type, std::int16_t);
  TTS_TYPE_IS(decltype(kwk::int32)::element_type, std::int32_t);
  TTS_TYPE_IS(decltype(kwk::int64)::element_type, std::int64_t);
  TTS_TYPE_IS(decltype(kwk::uint8)::element_type, std::uint8_t);
  TTS_TYPE_IS(decltype(kwk::uint16)::element_type, std::uint16_t);
  TTS_TYPE_IS(decltype(kwk::uint32)::element_type, std::uint32_t);
  TTS_TYPE_IS(decltype(kwk::uint64)::element_type, std::uint64_t);
};

TTS_CASE_TPL("Kind : a kind setting is retrievable through the options bag", tts::arithmetic_types)
<typename T>(tts::type<T>)
{
  auto o = kwk::options(kwk::as<T>());
  TTS_EQUAL(o[ kwk::kind ], kwk::as<T>());
};
