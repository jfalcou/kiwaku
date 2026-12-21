//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

namespace kwk
{
  //====================================================================================================================
  /**
    @ingroup memory
    @brief Backend of a blob that owns a region obtained from an allocator

    The class has two data members: `allocator` is a `kwk::any_allocator`, and `base_` is the
    pointer to the region. The constructor from an allocator, a size, and an alignment stores the
    allocator in `allocator`, then calls `allocate(allocator, size, alignment)`. A null result
    fails a `KIWAKU_ASSERT` unless `size` is 0. When `allocate` throws, no region exists, and the
    destructor of `allocator` deletes the erased allocator.

    The member `release()` calls `deallocate(allocator, base_)` unless `base_` is null, then sets
    `base_` to null. The destructor calls `release()`, and the move assignment calls `release()`
    before taking its argument's region. A move leaves `base_` null in the source. The class stores
    no size, so its copy constructor and its copy assignment are deleted, and a collection copies
    its region element by element. `swap` exchanges the allocators and the pointers.

    ## Example:
    @snippet{trimleft} doc/developer/storage_internals.cpp heap_blob
  **/
  //====================================================================================================================
  struct heap_blob
  {
    any_allocator allocator;
    std::byte*    base_   = nullptr;

    constexpr heap_blob() = default;

    template<kwk::concepts::allocator A>
    constexpr heap_blob(A a, std::size_t size, std::size_t alignment)
        : allocator(std::move(a))
        , base_ {static_cast<std::byte*>(allocate(allocator, size, alignment))}
    {
      KIWAKU_ASSERT(size == 0 || base_ != nullptr,
                    "[KIWAKU] - the allocator returned no region for a non-empty request");
    }

    // Copy is the collection's role : the blob does not know its size.
    heap_blob(heap_blob const&)            = delete;
    heap_blob& operator=(heap_blob const&) = delete;

    constexpr heap_blob(heap_blob&& other) noexcept
        : allocator(std::move(other.allocator))
        , base_(std::exchange(other.base_, nullptr))
    {
    }

    constexpr heap_blob& operator=(heap_blob&& other) noexcept
    {
      if(this != &other)
      {
        release();
        allocator = std::move(other.allocator);
        base_     = std::exchange(other.base_, nullptr);
      }
      return *this;
    }

    constexpr ~heap_blob() { release(); }

    std::byte*       get() noexcept { return base_; }
    std::byte const* get() const noexcept { return base_; }

    void             release()
    {
      if(base_)
      {
        deallocate(allocator, base_);
        base_ = nullptr;
      }
    }

    constexpr void swap(heap_blob& other) noexcept
    {
      if(this != &other)
      {
        allocator = std::exchange(other.allocator, std::move(allocator));
        base_     = std::exchange(other.base_, base_);
      }
    }

    friend constexpr void swap(heap_blob& self, heap_blob& other) noexcept
    {
      return self.swap(other);
    }
  };
}
