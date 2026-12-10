//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#undef NDEBUG
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>
#include <string>

TTS_CASE("kwk_config.hpp replaces the numeric types")
{
  TTS_TYPE_IS(kwk::config::size_type, std::int64_t);
  TTS_TYPE_IS(kwk::config::index_type, std::int16_t);
  TTS_TYPE_IS(kwk::config::position_type, std::uint32_t);
};

TTS_CASE("KIWAKU_ASSERT reports a false condition to overrides::assertion_failed")
{
  std::uint32_t const expected = __LINE__ + 4;

  try
  {
    KIWAKU_ASSERT(1 + 1 == 3, "[KIWAKU] - two extras", 42);
    TTS_FAIL("KIWAKU_ASSERT did not report");
  }
  catch(report const& r)
  {
    TTS_EQUAL(std::string(r.condition), std::string("1 + 1 == 3"));
    TTS_EQUAL(r.line, expected);
    TTS_EQUAL(r.extras, std::size_t {2});
  }
};

TTS_CASE("KIWAKU_ASSERT reports nothing for a true condition")
{
  TTS_NO_THROW(KIWAKU_ASSERT(1 + 1 == 2, "[KIWAKU] - never reported"));
};

TTS_CASE("KIWAKU_ASSUME reports like KIWAKU_ASSERT without NDEBUG")
{
  TTS_THROW(KIWAKU_ASSUME(1 + 1 == 3), report);
  TTS_NO_THROW(KIWAKU_ASSUME(1 + 1 == 2));
};
