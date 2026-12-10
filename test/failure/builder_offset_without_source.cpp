//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - kwk::offset needs a collection source to anchor against

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

int main()
{
  auto v = kwk::builder(kwk::options {kwk::callable = [](auto) { return 1.f; }, kwk::offset = 1});
}
