//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/traits.hpp>
#include <kiwaku/concepts.hpp>

namespace kwk
{
  //====================================================================================================================
  /**
    @class any_allocator
    @ingroup memory
    @brief Allocator that erases the type of another allocator

    The class stores one pointer to an object of a private class template `model_t<A>`, where `A`
    is the type of the erased allocator. `model_t<A>` stores a copy of the allocator and implements
    the three virtual functions of the private interface `api_t`, which allocate, free, and clone.
    The constructor from an allocator creates this object with `new`, and the destructor deletes
    it. A copy calls `clone()`, which creates a new `model_t<A>`, whereas a move transfers the
    pointer. A default-constructed object stores a null pointer.

    The free functions `allocate` and `deallocate` of the class call the virtual functions, and the
    class models `kwk::concepts::allocator`. `kwk::heap_blob` stores its allocator as an object of
    this class.

    ## Example:
    @snippet{trimleft} doc/developer/storage_internals.cpp any_allocator
  **/
  //====================================================================================================================
  struct any_allocator
  {
  private:
    struct api_t
    {
      virtual ~api_t() {}

      virtual void*  do_allocate(std::size_t, std::size_t) = 0;
      virtual void   do_deallocate(void*)                  = 0;
      virtual api_t* clone() const                         = 0;
    };

    template<concepts::allocator T> struct model_t final : api_t
    {
      using base_type = T;

      model_t()
          : object()
      {
      }

      model_t(base_type t)
          : object(std::move(t))
      {
      }

      void*  do_allocate(std::size_t n, std::size_t a) override { return allocate(object, n, a); }

      void   do_deallocate(void* b) override { deallocate(object, b); }

      api_t* clone() const override { return new model_t(object); }

    private:
      T object;
    };

  public:
    any_allocator() = default;

    template<typename T>
    any_allocator(T&& other)
        : object(new model_t<std::decay_t<T>>(KIWAKU_FWD(other)))
    {
    }

    template<typename T> any_allocator& operator=(T&& other)
    {
      object = clone_ptr<api_t>(new model_t<std::decay_t<T>>(KIWAKU_FWD(other)));
      return *this;
    }

    any_allocator(any_allocator&&)                 = default;
    any_allocator& operator=(any_allocator&&)      = default;
    any_allocator(any_allocator const&)            = default;
    any_allocator& operator=(any_allocator const&) = default;

    void           swap(any_allocator& other) noexcept { std::swap(object, other.object); }

    friend void    swap(any_allocator& a, any_allocator& b) noexcept { a.swap(b); }

    api_t*         get() const { return object.get(); }

  private:
    __::clone_ptr<api_t> object;
  };

  //====================================================================================================================
  /**
    @ingroup memory
    @brief Allocates data from an opaque allocator instance

    The function calls the virtual function `do_allocate` of the erased allocator. The behavior is
    undefined for a default-constructed `a`, which erases no allocator.

    @param a the allocator to use for the allocation.
    @param n the number of bytes to allocate.
    @param alignment the alignment of the region.
    @return a pointer to the newly allocated memory, a `void*`.

    ## Example:
    @snippet{trimleft} doc/developer/storage_internals.cpp any_allocator
  **/
  //====================================================================================================================
  [[nodiscard]] inline auto allocate(any_allocator& a, std::size_t n, std::size_t alignment)
  {
    return a.get()->do_allocate(n, alignment);
  }

  //====================================================================================================================
  /**
    @ingroup memory
    @brief Deallocates data from an opaque allocator instance

    The function calls the virtual function `do_deallocate` of the erased allocator. The behavior
    is undefined for a default-constructed `a`, which erases no allocator.

    @param a the allocator to use for the deallocation.
    @param ptr the pointer to the data to deallocate.

    ## Example:
    @snippet{trimleft} doc/developer/storage_internals.cpp any_allocator
  **/
  //====================================================================================================================
  inline void deallocate(any_allocator& a, void* ptr) { return a.get()->do_deallocate(ptr); }
}
