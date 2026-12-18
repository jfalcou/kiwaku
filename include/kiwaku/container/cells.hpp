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
  //! @ingroup kiwaku_developer_builder
  //! @brief Tag of the constructor of a collection that constructs the elements of a new table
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
    @brief Returns references to the leaves of the element at a slot of a collection

    The element is read through the topology of the collection, and its accessor is not called.

    @param c the collection, which has a storage.
    @param slot the slot of the element.
    @return a tuple of one reference per leaf, a single reference for a scalar kind.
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

  //! @ingroup kiwaku_developer_builder
  //! @brief Returns the stride of the walks over the elements of a collection: the canonical
  //!        stride of the shape for an associative collection, its stride otherwise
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

    The coordinates start at 0, the first axis is the outermost loop, and the slot is the sum of
    the products of each coordinate by the step of its axis.

    @param c the collection.
    @param stride the stride that gives the slot of a position.
    @param f the function, called as `f(slot, i...)`.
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

    `build` is called for each element as `build(make, slot, i...)`, and calls
    `make(leaf, args...)` to construct a leaf in place from `args`. When a constructor throws, the
    leaves already constructed are destroyed in the order of their construction, and the exception
    is thrown again. This handler is compiled only when exceptions are enabled,
    `KIWAKU_DEVICE_PASS` is not defined, and a leaf is not trivially destructible.

    @param c the table, whose elements are not constructed yet.
    @param stride the stride that gives the slot of a position.
    @param build the function that constructs the leaves of one element.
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

  //! @ingroup kiwaku_developer_builder
  //! @brief Value-initializes each leaf of a table, unless every leaf is trivially default
  //!        constructible
  template<typename Coll> constexpr void default_construct_cells(Coll& c)
  {
    using value_t = typename std::remove_cvref_t<Coll>::value_type;
    if constexpr(!all_leaves_v<value_t, leaf_trivially_default_constructible>)
      build_cells(c,
                  cell_stride(c),
                  [ & ](auto const& make, auto slot, auto...)
                  { kumi::for_each(make, cell_refs(c, slot)); });
  }

  //! @ingroup kiwaku_developer_builder
  //! @brief Destroys each leaf of a table, unless every leaf is trivially destructible or the
  //!        pointer of its storage is null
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

    @param out the table, whose elements are not constructed yet.
    @param in the collection to read, whose leaves are copied when it is an lvalue and moved when
           it is an rvalue.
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

    @param out the collection to write.
    @param in the collection to read, whose leaves are copied when it is an lvalue and moved when
           it is an rvalue.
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
    @brief The facts that select how a collection copies, moves, and destroys its elements

    The static constants `owning` and `stack` are true for a pack with a blob that owns its region,
    and for a region stored inside the collection. `trivial` is true for a kind whose leaves are
    all trivially copyable, and `destroy` for an owning collection with a leaf that is not
    trivially destructible.

    The class of a collection reads the three remaining constants to default its special members:
    `default_copy` for the copy constructor and the copy assignment, `default_move` for the move
    constructor, and `default_move_assign` for the move assignment.

    @tparam T the kind of the collection.
    @tparam Opts the types of the components of the collection.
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
