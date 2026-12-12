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

  template<typename Coll> constexpr auto cell_refs(Coll& c, kwk::config::position_type slot)
  {
    using value_t    = typename std::remove_cvref_t<Coll>::value_type;
    auto const& topo = c->topology();
    auto* const base = c->storage().data();
    if constexpr(kumi::concepts::product_type<value_t>)
      return topo.leaf_refs(base, slot, c->axes(), c->shape());
    else return kumi::forward_as_tuple(topo(base, slot, c->axes(), c->shape()));
  }

  template<typename Coll> constexpr auto cell_stride(Coll const& c)
  {
    if constexpr(collection_associative_v<std::remove_cvref_t<Coll>>)
      return kwk::to_stride(c->shape(), c->order());
    else return c->stride();
  }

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

  template<typename Coll> constexpr void default_construct_cells(Coll& c)
  {
    using value_t = typename std::remove_cvref_t<Coll>::value_type;
    if constexpr(!all_leaves_v<value_t, leaf_trivially_default_constructible>)
      build_cells(c,
                  cell_stride(c),
                  [ & ](auto const& make, auto slot, auto...)
                  { kumi::for_each(make, cell_refs(c, slot)); });
  }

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
