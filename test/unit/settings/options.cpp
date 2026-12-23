//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

#include <sstream>

using namespace kwk::literals;

TTS_CASE("Options: a bag prints the record of its option values")
{
  auto const         shp  = (kwk::of_shape = kwk::shape {2_c, 3});
  auto const         kind = kwk::as<float>();
  std::ostringstream bag, record, empty;

  bag << kwk::options(shp, kind);
  record << kumi::record {shp, kind};
  empty << kwk::options();

  TTS_EQUAL(bag.str(), record.str());
  TTS_EQUAL(empty.str(), std::string {"{}"});
};
