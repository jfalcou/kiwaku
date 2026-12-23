//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

#include <array>

//==================================================================================================
// The aliases are the cv-ref-stripped projection of the matching `->` property.
//==================================================================================================
TTS_CASE("Collection traits : the property aliases project a built table's components")
{
  using namespace kwk::literals;

  std::array<float, 6> ref = {0.f, 1.f, 2.f, 3.f, 4.f, 5.f};
  auto                 t   = kwk::table(kwk::source = ref, kwk::shape {2_c, 3_c});
  using T                  = decltype(t);

  TTS_TYPE_IS((kwk::shape_of_t<T>), (std::remove_cvref_t<decltype(t->shape())>));
  TTS_TYPE_IS((kwk::stride_of_t<T>), (std::remove_cvref_t<decltype(t->stride())>));
  TTS_TYPE_IS((kwk::layout_of_t<T>), (std::remove_cvref_t<decltype(t->layout())>));
  TTS_TYPE_IS((kwk::accessor_of_t<T>), (std::remove_cvref_t<decltype(t->accessor())>));
  TTS_TYPE_IS((kwk::axes_of_t<T>), (std::remove_cvref_t<decltype(t->axes())>));
  TTS_TYPE_IS((kwk::kind_of_t<T>), (std::remove_cvref_t<decltype(t->kind())>));

  // Concrete values : the static extents survive by value, and the value type is the kind's
  // element type (a scalar float for a uniform space).
  TTS_TYPE_IS((kwk::value_type<T>), float);
  TTS_TYPE_IS((typename kwk::kind_of_t<T>::element_type), float);
  TTS_EQUAL(t->shape(), (kwk::shape {2_c, 3_c}));

  // The storage projection is the blob wrapper : an inline stack blob when the geometry is fully
  // static, the dynamic heap blob when an explicit allocator is given.
  TTS_TYPE_IS((kwk::storage_of_t<T>), (kwk::blob<kwk::stack_allocator<24, alignof(float)>>));

  auto th  = kwk::table(kwk::source = ref, kwk::shape {4}, kwk::allocator = kwk::heap);
  using TH = decltype(th);
  TTS_TYPE_IS((kwk::storage_of_t<TH>), (kwk::blob<kwk::heap_allocator>));
  TTS_TYPE_IS((kwk::value_type<TH>), float);
};

//==================================================================================================
// A function-backed space owns no region : only its storage projection is rejected.
//==================================================================================================
TTS_CASE("Collection traits : the aliases are constrained to the collections that expose them")
{
  using namespace kwk::literals;

  int probe = 0;

  TTS_EXPECT_NOT_COMPILES(probe, { kwk::shape_of_t<decltype(probe)> {}; });
  TTS_EXPECT_NOT_COMPILES(probe, { kwk::stride_of_t<decltype(probe)> {}; });
  TTS_EXPECT_NOT_COMPILES(probe, { kwk::layout_of_t<decltype(probe)> {}; });
  TTS_EXPECT_NOT_COMPILES(probe, { kwk::accessor_of_t<decltype(probe)> {}; });
  TTS_EXPECT_NOT_COMPILES(probe, { kwk::value_type<decltype(probe)> {}; });

  constexpr auto flat = [](auto n) { return static_cast<int>(n); };
  auto           g    = kwk::generator(flat, kwk::shape {4_c});
  TTS_TYPE_IS((kwk::shape_of_t<decltype(g)>), (std::remove_cvref_t<decltype(g->shape())>));
  TTS_TYPE_IS((kwk::kind_of_t<decltype(g)>), (std::remove_cvref_t<decltype(g->kind())>));
  TTS_EXPECT_NOT_COMPILES(g, { kwk::storage_of_t<decltype(g)> {}; });
};
