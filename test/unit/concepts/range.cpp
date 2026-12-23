//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

#include <array>
#include <vector>

struct value_data
{
  using value_type = int;
  using size_type  = std::size_t;

  int*        begin() const;
  int*        end() const;
  std::size_t size() const;
  int         data() const;
};

TTS_CASE("kwk::data returns the address of a C array's first element")
{
  float flat[ 4 ]        = {1.f, 2.f, 3.f, 4.f};
  int   nested[ 2 ][ 3 ] = {
      {1, 2, 3},
      {4, 5, 6}
  };

  TTS_TYPE_IS(decltype(kwk::data(flat)), float*);
  TTS_EQUAL(kwk::data(flat), &flat[ 0 ]);
  TTS_TYPE_IS(decltype(kwk::data(nested)), int (*)[ 3 ]);
  TTS_EQUAL(kwk::data(nested), &nested[ 0 ]);
};

TTS_CASE("contiguous_range requires kwk::data to return a pointer")
{
  TTS_EXPECT(kwk::concepts::contiguous_range<float[ 4 ]>);
  TTS_EXPECT((kwk::concepts::contiguous_range<std::array<float, 4>>));
  TTS_EXPECT(kwk::concepts::contiguous_range<std::vector<float>>);
  TTS_EXPECT(kwk::concepts::range<value_data>);
  TTS_EXPECT(!kwk::concepts::contiguous_range<value_data>);
};
