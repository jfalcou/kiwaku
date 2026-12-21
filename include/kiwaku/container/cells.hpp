//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/configuration.hpp>
#include <kiwaku/concepts/collection.hpp>
#include <kiwaku/detail/product_type.hpp>
#include <kiwaku/detail/algorithm/for_each.hpp>
#include <kiwaku/detail/type_traits.hpp>
#include <kiwaku/memory/blob.hpp>
#include <kiwaku/utility/layout/stride.hpp>

#include <memory>
#include <new>
#include <type_traits>

namespace kwk::__
{
  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Tag of the collection constructor that constructs the elements of a new table

    The constructor takes the tag, a callable, and the components of the collection. It initializes
    the components, then calls the callable with the collection. `make_collection` gives it the
    function that fills the region of a table, so an exception thrown by the fill leaves the
    constructor and no destructor runs on elements that were not constructed.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp populate_t
  **/
  //====================================================================================================================
  struct populate_t
  {
  };

  template<typename Cell> using cell_value_t = std::remove_cvref_t<Cell>;

  template<typename T, template<typename> typename Trait>
  inline constexpr bool all_leaves_v = []<typename... L>(kumi::tuple<L...>*)
  { return (Trait<L>::value && ...); }(static_cast<kwk::leaves_t<T>*>(nullptr));

  template<typename T>
  struct leaf_trivially_destructible : std::is_trivially_destructible<std::remove_const_t<T>>
  {
  };

  template<typename T>
  struct leaf_trivially_copyable : std::is_trivially_copyable<std::remove_const_t<T>>
  {
  };

  template<typename T>
  struct leaf_trivially_default_constructible
      : std::is_trivially_default_constructible<std::remove_const_t<T>>
  {
  };

  template<typename Cell, typename... Args> constexpr void construct_cell(Cell& c, Args&&... args)
  {
    using T = std::remove_const_t<cell_value_t<Cell>>;
    ::new(const_cast<void*>(static_cast<void const*>(std::addressof(c)))) T(KIWAKU_FWD(args)...);
  }

  template<typename Cell> constexpr void destroy_cell(Cell& c) noexcept
  {
    using T = std::remove_const_t<cell_value_t<Cell>>;
    if constexpr(!std::is_trivially_destructible_v<T>) const_cast<T*>(std::addressof(c))->~T();
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Returns references to the leaves of the element at a collection slot

    The [leaves](@ref kwk_dev_record) of a record are separate objects of the region. The functions
    in `kiwaku/container/cells.hpp` and the builder function `flat_fill` construct, assign, and
    destroy an element leaf by leaf through this function.

    The element at the [slot](@ref kwk_dev_collection_members) is read through the topology of the
    collection, and its accessor is not called.

    @param c the collection, which has storage.
    @param slot the element's slot.
    @return a `kumi::tuple` of one reference per leaf, or of one reference for a scalar kind.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp cell_refs
  **/
  //====================================================================================================================
  template<typename Coll> constexpr auto cell_refs(Coll& c, kwk::config::position_type slot)
  {
    using value_t    = typename std::remove_cvref_t<Coll>::value_type;
    auto const& topo = c->topology();
    auto* const base = c->storage().data();
    if constexpr(kumi::concepts::product_type<value_t>)
      return topo.leaf_refs(base, c->region(), slot);
    else return kumi::forward_as_tuple(topo(base, slot));
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Returns the stride that the walks over a collection's elements use: the shape's
           canonical stride for an associative collection, and the collection's stride otherwise

    The finder of an associative collection resolves a key to a slot, so the elements of such a
    collection are at the slots 0 to `size() - 1` of its region, whatever its stride. The
    [canonical stride](@ref kwk_dev_extents_order) of its shape maps its positions to these slots.
    `default_construct_cells`, `destroy_cells`, `construct_cells`, and `assign_cells` walk the
    elements of a collection with the returned stride.

    @param c the collection.
    @return the stride.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp cell_stride
  **/
  //====================================================================================================================
  template<typename Coll> constexpr auto cell_stride(Coll const& c)
  {
    if constexpr(collection_associative_v<std::remove_cvref_t<Coll>>)
      return kwk::to_stride(c->shape(), c->order());
    else return c->stride();
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Calls a function with the slot and the coordinates of each element of a collection

    The functions in `kiwaku/container/cells.hpp` that walk the elements of a table call this
    function. It reads the shape of the collection alone, so a walk can run over a table whose
    elements are not constructed yet.

    The coordinates start at 0, and the first axis varies in the outermost loop. The
    [slot](@ref kwk_dev_collection_members) is the sum of the coordinates, each multiplied by the
    step of its axis.

    @param c the collection.
    @param stride the stride that gives the slot of a position.
    @param f the function, called as `f(slot, i...)`.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp for_each_cell
  **/
  //====================================================================================================================
  template<typename Coll, typename Stride, typename F>
  constexpr void for_each_cell(Coll& c, Stride const& stride, F f)
  {
    __::for_each(
        [ & ](auto... idxs)
        {
          auto const slot = static_cast<kwk::config::position_type>(
              __::positioned_dot(kumi::tuple {idxs...}, stride));
          f(slot, idxs...);
        },
        c->shape());
  }

  template<typename Coll, typename Stride>
  constexpr void destroy_leading_leaves(Coll& c, Stride const& stride, std::size_t count) noexcept
  {
    for_each_cell(c,
                  stride,
                  [ & ](auto slot, auto...)
                  {
                    kumi::for_each(
                        [ & ](auto& r)
                        {
                          if(count == 0) return;
                          destroy_cell(r);
                          --count;
                        },
                        cell_refs(c, slot));
                  });
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Constructs the leaves of every element of a table, and destroys them when a constructor
           throws

    `default_construct_cells`, `construct_cells`, and `flat_fill` of the builder construct the
    elements of a table through this function, which counts the leaves it has constructed.

    `build` is called for each element as `build(make, slot, i...)`, and calls
    `make(leaf, args...)` to construct a [leaf](@ref kwk_dev_record) in place from `args`. When a
    constructor throws, the leaves already constructed are destroyed in the order of their
    construction, and the exception is thrown again. This handler is compiled only when three
    conditions hold:
      - exceptions are enabled.
      - the code is outside the device pass of a CUDA or HIP compilation. **KIWAKU** defines
        `KIWAKU_DEVICE_PASS` in that pass.
      - a leaf is not trivially destructible.

    @param c the table, whose elements are not constructed yet or have trivially destructible
           leaves.
    @param stride the stride that gives the slot of a position.
    @param build the function that constructs the leaves of one element.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp build_cells
  **/
  //====================================================================================================================
  template<typename Coll, typename Stride, typename Build>
  constexpr void build_cells(Coll& c, Stride const& stride, Build build)
  {
    using value_t     = typename std::remove_cvref_t<Coll>::value_type;
    std::size_t built = 0;
    auto const  make  = [ & ](auto& cell, auto&&... args)
    {
      construct_cell(cell, KIWAKU_FWD(args)...);
      ++built;
    };
    auto const build_all = [ & ]
    { for_each_cell(c, stride, [ & ](auto slot, auto... idxs) { build(make, slot, idxs...); }); };
#if (defined(__cpp_exceptions) || defined(_CPPUNWIND)) && !defined(KIWAKU_DEVICE_PASS)
    if constexpr(!all_leaves_v<value_t, leaf_trivially_destructible>)
    {
      try
      {
        build_all();
      }
      catch(...)
      {
        destroy_leading_leaves(c, stride, built);
        throw;
      }
    }
    else build_all();
#else
    build_all();
#endif
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Value-initializes each leaf of a table, unless every leaf is trivially default
           constructible

    `populate_region` calls the function for a table built without a source. No constructor runs
    for a kind whose leaves are all trivially default constructible, and the elements then have the
    bytes of the region: zeros in a stack table, and the bytes that the allocator returns in a heap
    table.

    @param c the table, whose elements are not constructed yet or have trivially destructible
           leaves.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp default_construct_cells
  **/
  //====================================================================================================================
  template<typename Coll> constexpr void default_construct_cells(Coll& c)
  {
    using value_t = typename std::remove_cvref_t<Coll>::value_type;
    if constexpr(!all_leaves_v<value_t, leaf_trivially_default_constructible>)
      build_cells(c,
                  cell_stride(c),
                  [ & ](auto const& make, auto slot, auto...)
                  { kumi::for_each(make, cell_refs(c, slot)); });
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Destroys each leaf of a table, unless every leaf is trivially destructible or the
           table's storage pointer is null

    A collection's destructor calls the function when `cell_lifetime::destroy` is true, and a heap
    table's move assignment calls it before the table takes its argument's region. The storage
    pointer is null in a heap table that was moved from, which has no element.

    The destructor of the table destroys the leaves again, so a table whose destructor still runs
    must receive new elements after the call, from `default_construct_cells` for instance.

    @param c the table.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp destroy_cells
  **/
  //====================================================================================================================
  template<typename Coll> constexpr void destroy_cells(Coll& c) noexcept
  {
    using value_t = typename std::remove_cvref_t<Coll>::value_type;
    if constexpr(!all_leaves_v<value_t, leaf_trivially_destructible>)
      if(c->storage().data())
        for_each_cell(c,
                      cell_stride(c),
                      [ & ](auto slot, auto...)
                      { kumi::for_each([](auto& r) { destroy_cell(r); }, cell_refs(c, slot)); });
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Constructs each leaf of a table from the leaf of another collection at the same slot

    The copy constructor and the move constructor of a collection call the function when
    `cell_lifetime` does not default them, once the new table has its own storage.

    @param out the table, whose elements are not constructed yet or have trivially destructible
           leaves.
    @param in the collection to read, whose leaves are copied when it is an lvalue and moved when
           it is an rvalue.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp construct_cells
  **/
  //====================================================================================================================
  template<typename Out, typename In> constexpr void construct_cells(Out& out, In&& in)
  {
    build_cells(out,
                cell_stride(out),
                [ & ](auto const& make, auto slot, auto...)
                {
                  kumi::for_each([ & ](auto& o, auto& i) { make(o, __::forward_like<In>(i)); },
                                 cell_refs(out, slot),
                                 cell_refs(in, slot));
                });
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Assigns to each leaf of a collection the leaf of another collection at the same slot

    The copy assignment and the move assignment of a stack table call the function when
    `cell_lifetime` does not default them. The elements of a stack table are inside the collection,
    so they are assigned one by one, whereas a heap table takes a new region or the region of its
    argument.

    @param out the collection to write.
    @param in the collection to read, whose leaves are copied when it is an lvalue and moved when
           it is an rvalue.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp assign_cells
  **/
  //====================================================================================================================
  template<typename Out, typename In> constexpr void assign_cells(Out& out, In&& in)
  {
    for_each_cell(out,
                  cell_stride(out),
                  [ & ](auto slot, auto...)
                  {
                    kumi::for_each([](auto& o, auto& i) { o = __::forward_like<In>(i); },
                                   cell_refs(out, slot),
                                   cell_refs(in, slot));
                  });
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Traits class whose constants select how a collection copies, moves, and destroys its
           elements

    Each special member of a collection class has a defaulted and a written-out declaration.
    Their `requires` clauses test a constant of this class and its negation. Views and generators
    get defaulted members. The members of a table depend on its
    [storage and kind](@ref kwk_dev_collection_lifetime) through these constants:

    | Constant | Value |
    |----------|-------|
    | `owning` | true when the pack's blob owns its region |
    | `stack` | true when that region lies inside the collection |
    | `trivial` | true when every leaf is trivially copyable |
    | `destroy` | true when an `owning` collection has a leaf not trivially destructible |
    | `default_copy` | `!owning || (stack && trivial)` |
    | `default_move` | `!owning || !stack || trivial` |
    | `default_move_assign` | `default_copy || !(stack || destroy)` |

    `trivial` and `destroy` test each leaf type with its `const` qualifier removed.

    The defaulted declarations require these constants:
      - `default_copy`: the copy constructor and the copy assignment.
      - `default_move`: the move constructor.
      - `default_move_assign`: the move assignment.

    When `destroy` is true, the destructor calls `destroy_cells`.

    Defaulted members copy or move pointers for views and heap tables, and region bytes for stack
    tables. Moving a heap table leaves its pointer null.

    Written-out members work leaf by leaf. Their constructors build new storage, copying the
    argument's allocator for heap tables, and call `construct_cells`. Stack table assignments
    call `assign_cells`. Heap table copy assignment assigns a copy of its argument, so the target
    stays unchanged if that copy throws. Heap table move assignment calls `destroy_cells` before
    taking over its argument's region.

    @tparam T the [kind](@ref kwk_dev_record) of the collection.
    @tparam Opts the component types of the collection.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp cell_lifetime
  **/
  //====================================================================================================================
  template<typename T, typename... Opts> struct cell_lifetime
  {
    static constexpr bool owning       = (owning_blob_v<Opts> || ...);
    static constexpr bool stack        = (stack_blob_v<Opts> || ...);
    static constexpr bool trivial      = all_leaves_v<T, leaf_trivially_copyable>;
    static constexpr bool destroy      = owning && !all_leaves_v<T, leaf_trivially_destructible>;
    static constexpr bool default_copy = !owning || (stack && trivial);
    static constexpr bool default_move = !owning || !stack || trivial;
    static constexpr bool default_move_assign = default_copy || (!stack && !destroy);
  };
}
