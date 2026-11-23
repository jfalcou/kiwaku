//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>
#include "../../types.hpp"
#include <array>
#include <vector>

//==================================================================================================
// Uniform (scalar-kind) build matrix : static shape (inline storage) vs dynamic shape (heap-
// owned), from every source form, for both the owning `kwk::table` and the borrowed `kwk::view`.
// The two factories differ only in their backend (owning region vs borrowed pointer), so each
// matrix case runs once per factory from the shared precomputed list and reads the factory's
// `owning` fact for the sizeof expectations : the static table lands byte-for-byte in the object
// plus the one-byte accessor chain (rounded to 4), the dynamic table behind a 3-pointer heap
// blob, and the view — owning or not — as the borrowed pointer pair.
//==================================================================================================

TTS_CASE_TPL("Scalar collection : static shape from a C array", kwk::test::collection_factories)
<typename F>(tts::type<F>)
{
  using namespace kwk::literals;

  float       ref[ 7 ]  = {1, 2, 3, 4, 5, 6, 7};
  float const cref[ 7 ] = {1, 2, 3, 4, 5, 6, 7};

  auto        sz        = 7_c;
  auto        v         = F {}(kwk::source = ref, kwk::shape {sz});

  TTS_EQUAL(sizeof(v), (F::owning ? (7 * sizeof(float) + 4) : (2 * sizeof(void*))), REQUIRED);
  TTS_EQUAL(v.ndim, 1);
  TTS_EQUAL(v->size(), 7);
  TTS_EQUAL(v->shape(), kwk::shape {sz});
  TTS_EQUAL(v->kind(), (kwk::as<float>()));

  auto sz2 = 4_c;
  auto w   = F {}(kwk::source = cref, kwk::shape {sz2});

  TTS_EQUAL(sizeof(w), (F::owning ? (4 * sizeof(float) + 4) : (2 * sizeof(void*))), REQUIRED);
  TTS_EQUAL(w.ndim, 1);
  TTS_EQUAL(w->size(), 4);
  TTS_EQUAL(w->shape(), kwk::shape {sz2});
  TTS_EQUAL(w->kind(), (kwk::as<float const>()));
};

TTS_CASE_TPL("Scalar collection : static shape from std::array", kwk::test::collection_factories)
<typename F>(tts::type<F>)
{
  using namespace kwk::literals;

  std::array<float, 7>       ref  = {1, 2, 3, 4, 5, 6, 7};
  std::array<float, 7> const cref = {1, 2, 3, 4, 5, 6, 7};

  auto                       sz   = 7_c;
  auto                       v    = F {}(kwk::source = ref, kwk::shape {sz});

  TTS_EQUAL(sizeof(v), (F::owning ? (7 * sizeof(float) + 4) : (2 * sizeof(void*))), REQUIRED);
  TTS_EQUAL(v.ndim, 1);
  TTS_EQUAL(v->size(), 7);
  TTS_EQUAL(v->shape(), kwk::shape {sz});
  TTS_EQUAL(v->kind(), (kwk::as<float>()));

  auto sz2 = 4_c;
  auto w   = F {}(kwk::source = cref, kwk::shape {sz2});

  TTS_EQUAL(sizeof(w), (F::owning ? (4 * sizeof(float) + 4) : (2 * sizeof(void*))), REQUIRED);
  TTS_EQUAL(w.ndim, 1);
  TTS_EQUAL(w->size(), 4);
  TTS_EQUAL(w->shape(), kwk::shape {sz2});
  TTS_EQUAL(w->kind(), (kwk::as<float const>()));
};

TTS_CASE_TPL("Scalar collection : static shape from a ContiguousRange",
             kwk::test::collection_factories)
<typename F>(tts::type<F>)
{
  using namespace kwk::literals;

  std::vector<float>       ref  = {1, 2, 3, 4, 5, 6, 7};
  std::vector<float> const cref = {1, 2, 3, 4, 5, 6, 7};

  auto                     sz   = 7_c;
  auto                     v    = F {}(kwk::source = ref, kwk::shape {sz});

  TTS_EQUAL(sizeof(v), (F::owning ? (7 * sizeof(float) + 4) : (2 * sizeof(void*))), REQUIRED);
  TTS_EQUAL(v.ndim, 1);
  TTS_EQUAL(v->size(), 7);
  TTS_EQUAL(v->shape(), kwk::shape {sz});
  TTS_EQUAL(v->kind(), (kwk::as<float>()));

  auto sz2 = 5_c;
  auto w   = F {}(kwk::source = cref, kwk::shape {sz2});

  TTS_EQUAL(sizeof(w), (F::owning ? (5 * sizeof(float) + 4) : (2 * sizeof(void*))), REQUIRED);
  TTS_EQUAL(w.ndim, 1);
  TTS_EQUAL(w->size(), 5);
  TTS_EQUAL(w->shape(), kwk::shape {sz2});
  TTS_EQUAL(w->kind(), (kwk::as<float const>()));
};

TTS_CASE_TPL("Scalar collection : static shape from a pointer", kwk::test::collection_factories)
<typename F>(tts::type<F>)
{
  using namespace kwk::literals;

  std::vector<float>       ref  = {1, 2, 3, 4, 5, 6, 7};
  std::vector<float> const cref = {1, 2, 3, 4, 5, 6, 7};

  auto                     sz   = 7_c;
  auto                     v    = F {}(kwk::source = ref.data(), kwk::shape {sz});

  TTS_EQUAL(sizeof(v), (F::owning ? (7 * sizeof(float) + 4) : (2 * sizeof(void*))), REQUIRED);
  TTS_EQUAL(v.ndim, 1);
  TTS_EQUAL(v->size(), 7);
  TTS_EQUAL(v->shape(), kwk::shape {sz});
  TTS_EQUAL(v->kind(), (kwk::as<float>()));

  auto sz2 = 5_c;
  auto w   = F {}(kwk::source = cref.data(), kwk::shape {sz2});

  TTS_EQUAL(sizeof(w), (F::owning ? (5 * sizeof(float) + 4) : (2 * sizeof(void*))), REQUIRED);
  TTS_EQUAL(w.ndim, 1);
  TTS_EQUAL(w->size(), 5);
  TTS_EQUAL(w->shape(), kwk::shape {sz2});
  TTS_EQUAL(w->kind(), (kwk::as<float const>()));
};

TTS_CASE_TPL("Scalar collection : dynamic shape from a C array", kwk::test::collection_factories)
<typename F>(tts::type<F>)
{
  float       ref[ 7 ]  = {1, 2, 3, 4, 5, 6, 7};
  float const cref[ 7 ] = {1, 2, 3, 4, 5, 6, 7};

  auto        sz        = 7;
  auto        v         = F {}(kwk::source = ref, kwk::shape {sz});

  // sizeof(ptr) + sizeof(deleter) + dynamic_size (owning) / the borrowed pointer pair (view)
  TTS_EQUAL(sizeof(v), (F::owning ? (3 * sizeof(void*)) : (2 * sizeof(void*))), REQUIRED);
  TTS_EQUAL(v.ndim, 1);
  TTS_EQUAL(v->size(), 7);
  TTS_EQUAL(v->shape(), kwk::shape {sz});
  TTS_EQUAL(v->kind(), (kwk::as<float>()));

  for(std::size_t i = 0; i < static_cast<std::size_t>(v->size()); ++i) TTS_EQUAL(v[ i ], ref[ i ]);
  TTS_EXPECT_COMPILES(v, { v[ 0 ] = 3.f; });

  sz     = 4;
  auto w = F {}(kwk::source = cref, kwk::shape {sz});

  TTS_EQUAL(sizeof(w), (F::owning ? (3 * sizeof(void*)) : (2 * sizeof(void*))), REQUIRED);
  TTS_EQUAL(w.ndim, 1);
  TTS_EQUAL(w->size(), 4);
  TTS_EQUAL(w->shape(), kwk::shape {sz});
  TTS_EQUAL(w->kind(), (kwk::as<float const>()));

  for(std::size_t i = 0; i < static_cast<std::size_t>(w->size()); ++i) TTS_EQUAL(w[ i ], cref[ i ]);
  TTS_EXPECT_NOT_COMPILES(w, { w[ 0 ] = 3.f; });
};

TTS_CASE_TPL("Scalar collection : dynamic shape from std::array", kwk::test::collection_factories)
<typename F>(tts::type<F>)
{
  std::array<float, 7>       ref  = {1, 2, 3, 4, 5, 6, 7};
  std::array<float, 7> const cref = {1, 2, 3, 4, 5, 6, 7};

  auto                       sz   = 7;
  auto                       v    = F {}(kwk::source = ref, kwk::shape {sz});

  TTS_EQUAL(sizeof(v), (F::owning ? (3 * sizeof(void*)) : (2 * sizeof(void*))), REQUIRED);
  TTS_EQUAL(v.ndim, 1);
  TTS_EQUAL(v->size(), 7);
  TTS_EQUAL(v->shape(), kwk::shape {sz});
  TTS_EQUAL(v->kind(), (kwk::as<float>()));

  for(std::size_t i = 0; i < static_cast<std::size_t>(v->size()); ++i) TTS_EQUAL(v[ i ], ref[ i ]);
  TTS_EXPECT_COMPILES(v, { v[ 0 ] = 3.f; });

  sz     = 4;
  auto w = F {}(kwk::source = cref, kwk::shape {sz});

  TTS_EQUAL(sizeof(w), (F::owning ? (3 * sizeof(void*)) : (2 * sizeof(void*))), REQUIRED);
  TTS_EQUAL(w.ndim, 1);
  TTS_EQUAL(w->size(), 4);
  TTS_EQUAL(w->shape(), kwk::shape {sz});
  TTS_EQUAL(w->kind(), (kwk::as<float const>()));

  for(std::size_t i = 0; i < static_cast<std::size_t>(w->size()); ++i) TTS_EQUAL(w[ i ], cref[ i ]);
  TTS_EXPECT_NOT_COMPILES(w, { w[ 0 ] = 3.f; });
};

TTS_CASE_TPL("Scalar collection : dynamic shape from a ContiguousRange",
             kwk::test::collection_factories)
<typename F>(tts::type<F>)
{
  std::vector<float>       ref  = {1, 2, 3, 4, 5, 6, 7};
  std::vector<float> const cref = {1, 2, 3, 4, 5, 6, 7};

  auto                     sz   = 7;
  auto                     v    = F {}(kwk::source = ref, kwk::shape {sz});

  TTS_EQUAL(sizeof(v), (F::owning ? (3 * sizeof(void*)) : (2 * sizeof(void*))), REQUIRED);
  TTS_EQUAL(v.ndim, 1);
  TTS_EQUAL(v->size(), 7);
  TTS_EQUAL(v->shape(), kwk::shape {sz});
  TTS_EQUAL(v->kind(), (kwk::as<float>()));

  for(std::size_t i = 0; i < static_cast<std::size_t>(v->size()); ++i) TTS_EQUAL(v[ i ], ref[ i ]);
  TTS_EXPECT_COMPILES(v, { v[ 0 ] = 3.f; });

  sz     = 5;
  auto w = F {}(kwk::source = cref, kwk::shape {sz});

  TTS_EQUAL(sizeof(w), (F::owning ? (3 * sizeof(void*)) : (2 * sizeof(void*))), REQUIRED);
  TTS_EQUAL(w.ndim, 1);
  TTS_EQUAL(w->size(), 5);
  TTS_EQUAL(w->shape(), kwk::shape {sz});
  TTS_EQUAL(w->kind(), (kwk::as<float const>()));

  for(std::size_t i = 0; i < static_cast<std::size_t>(w->size()); ++i) TTS_EQUAL(w[ i ], cref[ i ]);
  TTS_EXPECT_NOT_COMPILES(w, { w[ 0 ] = 3.f; });
};

TTS_CASE_TPL("Scalar collection : dynamic shape from a pointer", kwk::test::collection_factories)
<typename F>(tts::type<F>)
{
  std::vector<float>       ref  = {1, 2, 3, 4, 5, 6, 7};
  std::vector<float> const cref = {1, 2, 3, 4, 5, 6, 7};

  auto                     sz   = 7;
  auto                     v    = F {}(kwk::source = ref.data(), kwk::shape {sz});

  TTS_EQUAL(sizeof(v), (F::owning ? (3 * sizeof(void*)) : (2 * sizeof(void*))), REQUIRED);
  TTS_EQUAL(v.ndim, 1);
  TTS_EQUAL(v->size(), 7);
  TTS_EQUAL(v->shape(), kwk::shape {sz});
  TTS_EQUAL(v->kind(), (kwk::as<float>()));

  for(std::size_t i = 0; i < static_cast<std::size_t>(v->size()); ++i) TTS_EQUAL(v[ i ], ref[ i ]);
  TTS_EXPECT_COMPILES(v, { v[ 0 ] = 3.f; });

  sz     = 5;
  auto w = F {}(kwk::source = cref.data(), kwk::shape {sz});

  TTS_EQUAL(sizeof(w), (F::owning ? (3 * sizeof(void*)) : (2 * sizeof(void*))), REQUIRED);
  TTS_EQUAL(w.ndim, 1);
  TTS_EQUAL(w->size(), 5);
  TTS_EQUAL(w->shape(), kwk::shape {sz});
  TTS_EQUAL(w->kind(), (kwk::as<float const>()));

  for(std::size_t i = 0; i < static_cast<std::size_t>(w->size()); ++i) TTS_EQUAL(w[ i ], cref[ i ]);
  TTS_EXPECT_NOT_COMPILES(w, { w[ 0 ] = 3.f; });
};
