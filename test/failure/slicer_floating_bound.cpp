//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - the bounds and the step of a slicer are integral values

#include <kiwaku/kiwaku.hpp>

int main() { auto s = kwk::reshape(kwk::shape {7}, kwk::slicer {kwk::_, kwk::end - 1.5, 1}); }
