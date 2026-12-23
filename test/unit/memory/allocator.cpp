//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>
#include <algorithm>
#include <cstdint>

struct box
{
  box() noexcept
      : alloc()
      , data_()
      , size_()
  {
  }

  template<kwk::concepts::allocator A>
  box(std::size_t n, A a)
      : alloc(std::move(a))
      , data_(reinterpret_cast<float*>(allocate(alloc, n * sizeof(float), alignof(float))))
      , size_(n)
  {
  }

  box(box const& that)
      : box(that.size_, that.alloc)
  {
    std::copy(that.begin(), that.end(), data());
  }

  box(box&& that) noexcept
      : box()
  {
    swap(that);
  }

  box& operator=(box const& other)
  {
    box that(other);
    swap(that);
    return *this;
  }

  box& operator=(box&& other) noexcept
  {
    box that(std::move(other));
    swap(that);
    return *this;
  }

  float&       get(int i) noexcept { return data()[ i ]; }

  float        get(int i) const noexcept { return data()[ i ]; }

  float*       data() noexcept { return data_; }

  float const* data() const noexcept { return data_; }

  float*       begin() noexcept { return data(); }

  float const* begin() const noexcept { return data(); }

  float*       end() noexcept { return begin() + size_; }

  float const* end() const noexcept { return begin() + size_; }

  ~box()
  {
    if(size_ != 0) deallocate(alloc, data_);
  }

  void swap(box& b) noexcept
  {
    alloc.swap(b.alloc);
    std::swap(data_, b.data_);
    std::swap(size_, b.size_);
  }

  kwk::any_allocator alloc;
  float*             data_;
  std::size_t        size_;
};

TTS_CASE("Any allocator : a value-semantic container copies, moves and swaps its allocation")
{
  box b0(5, kwk::heap);
  box b1(7, kwk::heap);

  for(int i = 0; i < 5; i++) b0.get(i) = 1.f / static_cast<float>(1 + i);
  for(int i = 0; i < 7; i++) b1.get(i) = 1.5f * static_cast<float>(1 + i);

  TTS_EQUAL(b0.get(0), 1.f);
  TTS_EQUAL(b0.get(1), 1.f / 2);
  TTS_EQUAL(b0.get(2), 1.f / 3);
  TTS_EQUAL(b0.get(3), 1.f / 4);
  TTS_EQUAL(b0.get(4), 1.f / 5);

  TTS_EQUAL(b1.get(0), 1.5f);
  TTS_EQUAL(b1.get(1), 1.5f * 2);
  TTS_EQUAL(b1.get(2), 1.5f * 3);
  TTS_EQUAL(b1.get(3), 1.5f * 4);
  TTS_EQUAL(b1.get(4), 1.5f * 5);
  TTS_EQUAL(b1.get(5), 1.5f * 6);
  TTS_EQUAL(b1.get(6), 1.5f * 7);

  box b2 = b1;

  TTS_EQUAL(b2.get(0), 1.5f);
  TTS_EQUAL(b2.get(1), 1.5f * 2);
  TTS_EQUAL(b2.get(2), 1.5f * 3);
  TTS_EQUAL(b2.get(3), 1.5f * 4);
  TTS_EQUAL(b2.get(4), 1.5f * 5);
  TTS_EQUAL(b2.get(5), 1.5f * 6);
  TTS_EQUAL(b2.get(6), 1.5f * 7);

  b1 = b0;

  TTS_EQUAL(b1.get(0), 1.f);
  TTS_EQUAL(b1.get(1), 1.f / 2);
  TTS_EQUAL(b1.get(2), 1.f / 3);
  TTS_EQUAL(b1.get(3), 1.f / 4);
  TTS_EQUAL(b1.get(4), 1.f / 5);

  b2 = std::move(b0);

  TTS_EQUAL(b2.get(0), 1.f);
  TTS_EQUAL(b2.get(1), 1.f / 2);
  TTS_EQUAL(b2.get(2), 1.f / 3);
  TTS_EQUAL(b2.get(3), 1.f / 4);
  TTS_EQUAL(b2.get(4), 1.f / 5);
};

TTS_CASE("Any allocator : a self-move keeps the allocator")
{
  kwk::any_allocator a     = kwk::heap;
  auto&              alias = a;
  a                        = std::move(alias);

  TTS_EXPECT(a.get() != nullptr);
  auto* p = allocate(a, 16, 16);
  TTS_EXPECT(p != nullptr);
  deallocate(a, p);
};

struct tally_allocator
{
  std::size_t* live;

  friend void* allocate(tally_allocator& a, std::size_t size, std::size_t alignment)
  {
    ++*a.live;
    return allocate(kwk::heap, size, alignment);
  }

  friend void deallocate(tally_allocator& a, void* ptr)
  {
    --*a.live;
    deallocate(kwk::heap, ptr);
  }
};

TTS_CASE("kwk::table and its copy allocate through copies of an allocator with state")
{
  std::size_t live = 0;
  {
    auto t = kwk::table(kwk::shape {4}, kwk::as<float>(), kwk::allocator = tally_allocator {&live});
    TTS_EQUAL(live, std::size_t {1});

    auto u = t;
    TTS_EQUAL(live, std::size_t {2});
  }
  TTS_EQUAL(live, std::size_t {0});
};

TTS_CASE("kwk::any_allocator copies a non-const object through its copy constructor and assignment")
{
  kwk::any_allocator a = kwk::heap;
  kwk::any_allocator b = a;
  kwk::any_allocator c;
  c = a;

  TTS_EXPECT(c.get() != nullptr);
  TTS_EXPECT(c.get() != a.get());

  TTS_EXPECT(b.get() != nullptr);
  TTS_EXPECT(b.get() != a.get());
  auto* p = allocate(b, 16, 16);
  TTS_EXPECT(p != nullptr);
  deallocate(b, p);
};

TTS_CASE("kwk::any_allocator assigns an allocator")
{
  kwk::any_allocator a;
  a       = kwk::heap;

  auto* p = allocate(a, 16, 16);
  TTS_EXPECT(p != nullptr);
  deallocate(a, p);
};

struct int_allocator
{
};

int  allocate(int_allocator&, std::size_t, std::size_t);
void deallocate(int_allocator&, void*);

TTS_CASE("kwk::any_allocator accepts only models of kwk::concepts::allocator")
{
  int                value = 0;
  int_allocator      wrong;
  kwk::any_allocator a;

  TTS_EXPECT_NOT(kwk::concepts::allocator<int_allocator>);
  TTS_EXPECT_NOT_COMPILES(value, { kwk::any_allocator {value}; });
  TTS_EXPECT_NOT_COMPILES(wrong, { kwk::any_allocator {wrong}; });
  TTS_EXPECT_NOT_COMPILES(a, value, { a = value; });
};

TTS_CASE("allocate and deallocate on a default-constructed kwk::any_allocator fail a KIWAKU_ASSERT")
{
  kwk::any_allocator none;

  TTS_THROW((void)allocate(none, 16, 16), char const*);
  TTS_THROW(deallocate(none, nullptr), char const*);
};

struct alignas(4096) page
{
  float v[ 4 ];
};

TTS_CASE("Heap table : the region and the one of its copy follow the alignment of the element type")
{
  auto t = kwk::table(kwk::shape {3}, kwk::as<page>());
  auto c = t;

  TTS_EQUAL(reinterpret_cast<std::uintptr_t>(t->storage().data()) % alignof(page),
            std::uintptr_t {0});
  TTS_EQUAL(reinterpret_cast<std::uintptr_t>(c->storage().data()) % alignof(page),
            std::uintptr_t {0});
};
