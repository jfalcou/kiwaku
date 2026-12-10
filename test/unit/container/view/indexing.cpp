//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
/*
  Shared view interface guarantees : boundary-condition indexing (clamp / tile / mirror) on a
  borrowed view. (The scalar build/indexing matrix, the tiled scalar views and the
  const-soundness case live in test/unit/collection/scalar/.)
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

TTS_CASE("View : boundary-condition indexing (clamp / tile / mirror)")
{
  TTS_WHEN(" - Initialize containers with boundary conditions")
  {
    using kwk::_;
    using namespace kwk::literals;

    float          ref[ 7 ] = {1, 2, 3, 4, 5, 6, 7};

    std::ptrdiff_t N        = std::ptrdiff_t(7);

    auto           v_clamp  = kwk::view(kwk::source = ref, kwk::shape {N}, kwk::clamp);
    auto           v_tiled  = kwk::view(kwk::source = ref, kwk::shape {N}, kwk::wrap);
    auto           v_mirror = kwk::view(kwk::source = ref, kwk::shape {N}, kwk::mirror);

    TTS_AND_THEN("- Check clamping")
    {
      for(std::ptrdiff_t i = 0; i < N; ++i) TTS_EQUAL(v_clamp[ i ], ref[ i ]);

      for(std::ptrdiff_t i = N; i < 2 * N; ++i) TTS_EQUAL(v_clamp[ i ], ref[ N - 1 ]);

      for(std::ptrdiff_t i = -N; i < 0; ++i) TTS_EQUAL(v_clamp[ i ], ref[ 0 ]);
    }

    TTS_AND_THEN("- Check tiling (Periodicity)")
    {
      for(std::ptrdiff_t i = 0; i < N; ++i) TTS_EQUAL(v_tiled[ i ], ref[ i ]);

      for(std::ptrdiff_t i = N; i < 2 * N; ++i) TTS_EQUAL(v_tiled[ i ], ref[ i - N ]);

      for(std::ptrdiff_t i = -1; i >= -N; --i) TTS_EQUAL(v_tiled[ i ], ref[ N + i ]);
    }

    TTS_AND_THEN("- Check mirroring")
    {
      auto expected_mirror_idx = [](std::ptrdiff_t i, std::ptrdiff_t size)
      {
        if(size <= 1) return std::ptrdiff_t {0};
        std::ptrdiff_t period = 2 * (size - 1);
        std::ptrdiff_t x      = i % period;
        if(x < 0) x += period;
        return (x < size) ? x : (period - x);
      };

      for(std::ptrdiff_t i = 0; i < N; ++i)
        TTS_EQUAL(v_mirror[ i ], ref[ expected_mirror_idx(i, N) ]);

      for(std::ptrdiff_t i = N; i < 2 * N; ++i)
        TTS_EQUAL(v_mirror[ i ], ref[ expected_mirror_idx(i, N) ]);

      for(std::ptrdiff_t i = -1; i >= -N; --i)
        TTS_EQUAL(v_mirror[ i ], ref[ expected_mirror_idx(i, N) ]);
    }
  }
};
