//======================================================================================================================
/**
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
**/
//======================================================================================================================
#include <kiwaku/kiwaku.hpp>
#include <iostream>

struct box
{
  template<kwk::concepts::allocator A>
  box(std::size_t n, A a)
      : alloc(std::move(a))
      , data_(reinterpret_cast<float*>(allocate(alloc, n * sizeof(float))))
      , size_(n)
  {
  }

  ~box()
  {
    if(size_ != 0) deallocate(alloc, data_);
  }

  float&             get(std::size_t i) noexcept { return data_[ i ]; }
  float const&       get(std::size_t i) const noexcept { return data_[ i ]; }

  kwk::any_allocator alloc;
  float*             data_;
  std::size_t        size_;
};

// A non-trivial element type so initialize/destroy are observable.
struct tracked
{
  inline static int alive = 0;
  int               v;
  tracked()
      : v {42}
  {
    ++alive;
  }
  ~tracked() { --alive; }
};

int main()
{
  using namespace kwk::literals;

  // kwk::heap allocates with malloc/free through the allocator concept.
  {
    kwk::heap_allocator alloc;
    auto                m = allocate(alloc, 64); // non-null
    std::cout << "heap allocate -> " << (m != nullptr) << "\n";
    deallocate(alloc, m);
  }

  // any_allocator type-erases any allocator satisfying the concept.
  box b(5, kwk::heap);
  for(std::size_t i = 0; i < 5; ++i) b.get(i) = 1.f + static_cast<float>(i);
  std::cout << "box heap values: ";
  for(std::size_t i = 0; i < 5; ++i) std::cout << b.get(i) << " ";
  std::cout << "\n";

  // A stack allocator requests a fixed-size, aligned inline region (it backs a kwk::blob built
  // from the stack_allocator intent).
  kwk::stack_allocator<256, 16> st;
  std::cout << "stack allocator size " << sizeof(st) << "\n";

  // An OWNING blob : raw bytes allocated through an allocator, freed when the blob is destroyed.
  {
    kwk::blob<kwk::heap_allocator> own(kwk::heap, 4 * sizeof(float));
    auto*                          f = reinterpret_cast<float*>(own.data());
    f[ 0 ]                           = 1.5f;
    std::cout << "owning blob first float " << f[ 0 ] << "\n";
  }

  // A BORROWED blob : an externally-owned region, addressed as bytes (no allocation, no free).
  alignas(std::max_align_t) std::byte raw[ 16 ];
  kwk::blob<kwk::shallow_blob<true>>  borrowed(raw);
  std::cout << "borrowed blob aliases raw " << (borrowed.data() == raw) << "\n";

  // A const pointer yields a READ-ONLY blob : data() is std::byte const* even through a
  // non-const blob, so the read-only-ness is visible at the type level.
  {
    float const                         cdata[ 3 ] = {1.f, 2.f, 3.f};
    std::byte const*                    cptr       = reinterpret_cast<std::byte const*>(cdata);
    kwk::blob<kwk::shallow_blob<false>> readonly(cptr);
    static_assert(std::same_as<decltype(readonly.data()), std::byte const*>);
    std::cout << "read-only blob first value "
              << reinterpret_cast<float const*>(readonly.data())[ 0 ] << "\n";
  }

  // The memory algorithms work through the collection's position operator.
  auto src = kwk::table(kwk::shape {2_c, 2_c});
  kwk::fill(src, 3.5f);
  auto dst = kwk::table(kwk::shape {2_c, 2_c});
  kwk::copy(dst, src);
  std::cout << "fill+copy dst[1, 0] = " << dst[ 1, 0 ] << "\n";

  // initialize / destroy manage the lifetime of cells holding non-trivial element types.
  {
    auto      t      = kwk::table(kwk::shape {4_c}, kwk::as<tracked>());
    int const before = tracked::alive;
    kwk::initialize(t);
    std::cout << "initialize -> " << (tracked::alive - before) << " live objects\n";
    kwk::destroy(t);
    std::cout << "destroy    -> " << (tracked::alive - before) << " live objects\n";
  }
}
