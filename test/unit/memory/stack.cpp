//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

#include <cstddef>
#include <cstdint>

//==================================================================================================
// `stack_allocator<Size, Alignment>` is a pure type-level hint : it carries a single marker byte
// and no allocate/deallocate, so it never models `kwk::concepts::allocator`.
//==================================================================================================
TTS_CASE("Stack allocator : the stack tag is an empty size/alignment hint")
{
  TTS_TYPE_IS(std::remove_cvref_t<decltype(kwk::stack<128, 16>)>, (kwk::stack_allocator<128, 16>));

  // The tag is empty : one byte of state.
  TTS_CONSTEXPR_EQUAL(sizeof(kwk::stack_allocator<128, 16>), std::size_t {1});

  // A hint is not an allocator : `stack` never satisfies the allocator requirements, where an
  // allocating backend does.
  TTS_CONSTEXPR_EQUAL((kwk::concepts::allocator<kwk::stack_allocator<128, 16>>), false);
  TTS_CONSTEXPR_EQUAL((kwk::concepts::allocator<kwk::heap_allocator>), true);
};

//==================================================================================================
// `stack_blob` is the owning backend the hint selects : its region is an inline `std::byte` array
// at the requested alignment, exposed read-only through the const overload of `get()`.
//==================================================================================================
TTS_CASE("Stack blob : the region is an inline, aligned byte array")
{
  kwk::stack_blob<16>        a {};
  kwk::stack_blob<16> const& ca = a;

  // The array is the object's only member : get() points inside the blob itself.
  TTS_EQUAL(static_cast<void*>(a.get()), static_cast<void*>(&a));
  TTS_EQUAL(static_cast<void const*>(ca.get()), static_cast<void const*>(&a));

  // The default alignment is the platform's max alignment ; an explicit one is honored.
  TTS_CONSTEXPR_EQUAL(alignof(kwk::stack_blob<16>), alignof(std::max_align_t));
  TTS_CONSTEXPR_EQUAL(alignof(kwk::stack_blob<16, 64>), std::size_t {64});

  // A size that is not a multiple of the alignment pads up ; a multiple stays exact.
  TTS_CONSTEXPR_EQUAL(sizeof(kwk::stack_blob<16>), std::size_t {16});
  TTS_CONSTEXPR_EQUAL(sizeof(kwk::stack_blob<17>) >= 17, true);
  TTS_CONSTEXPR_EQUAL(sizeof(kwk::stack_blob<17>) % alignof(kwk::stack_blob<17>), std::size_t {0});
  TTS_CONSTEXPR_EQUAL(sizeof(kwk::stack_blob<16, 64>), std::size_t {64});

  a.get()[ 0 ]  = std::byte {42};
  a.get()[ 15 ] = std::byte {9};
  TTS_EQUAL(std::to_integer<int>(a.get()[ 0 ]), 42);
  TTS_EQUAL(std::to_integer<int>(a.get()[ 15 ]), 9);

  // The const overload yields a read-only pointer to that same region.
  TTS_TYPE_IS(decltype(a.get()), (std::byte*));
  TTS_TYPE_IS(decltype(ca.get()), (std::byte const*));

  // An explicitly aligned blob is aligned in memory, not only in type.
  kwk::stack_blob<16, 64> al {};
  TTS_EQUAL(reinterpret_cast<std::uintptr_t>(al.get()) % 64, std::uintptr_t {0});
};

//==================================================================================================
// `swap` moves the whole region between two backends : the member and the ADL friend are one and
// the same operation, so two exchanges bring each region back unchanged.
//==================================================================================================
TTS_CASE("Stack blob : swap exchanges the whole region between two backends")
{
  kwk::stack_blob<16> a {};
  kwk::stack_blob<16> b {};

  for(int i = 0; i < 16; ++i)
  {
    a.get()[ i ] = static_cast<std::byte>(i);
    b.get()[ i ] = static_cast<std::byte>(i + 16);
  }

  // ADL friend swap, then the member swap : together they are the identity.
  swap(a, b);
  a.swap(b);

  TTS_EQUAL(std::to_integer<int>(a.get()[ 0 ]), 0);
  TTS_EQUAL(std::to_integer<int>(a.get()[ 15 ]), 15);
  TTS_EQUAL(std::to_integer<int>(b.get()[ 0 ]), 16);
  TTS_EQUAL(std::to_integer<int>(b.get()[ 15 ]), 31);

  // A single ADL swap really moves the whole region over.
  swap(a, b);
  TTS_EQUAL(std::to_integer<int>(a.get()[ 0 ]), 16);
  TTS_EQUAL(std::to_integer<int>(b.get()[ 0 ]), 0);
};

TTS_CASE("Stack blob : an empty region is a one-byte array")
{
  using namespace kwk::literals;
  auto empty = kwk::table(kwk::shape {0_c}, kwk::as<float>());

  TTS_CONSTEXPR_EQUAL(sizeof(kwk::stack_blob<0, 1>), std::size_t {1});
  TTS_EQUAL(empty->size(), 0);
};

TTS_CASE("Stack blob : a static table stores its elements inline up to kwk::config::stack_limit()")
{
  using namespace kwk::literals;
  auto at_limit = kwk::table(kwk::shape {512_c}, kwk::as<double>());
  auto past     = kwk::table(kwk::shape {513_c}, kwk::as<double>());

  TTS_CONSTEXPR_EQUAL(kwk::config::stack_limit(), std::size_t {4096});
  TTS_CONSTEXPR_EXPECT(sizeof(at_limit) >= 4096);
  TTS_CONSTEXPR_EXPECT(sizeof(past) < 4096);
};

TTS_CASE("Stack blob : an explicit heap allocator keeps the static shape of a small table")
{
  using namespace kwk::literals;
  auto h = kwk::table(kwk::shape {5_c, 5_c}, kwk::as<double>(), kwk::allocator = kwk::heap);

  TTS_CONSTEXPR_EXPECT(sizeof(h) < 25 * sizeof(double));
  TTS_CONSTEXPR_EXPECT(kwk::concepts::fully_static<std::remove_cvref_t<decltype(h->shape())>>);
};
