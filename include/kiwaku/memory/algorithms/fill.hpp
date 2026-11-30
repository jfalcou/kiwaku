//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/detail/detail.hpp>
#include <kiwaku/detail/product_type.hpp>
#include <kiwaku/concepts.hpp>
#include <kiwaku/configuration.hpp>
#include <kiwaku/settings/source.hpp>

#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <type_traits>

namespace kwk
{
  namespace __
  {
    // The element kind a TOPOLOGY paces : the bundle's `kind_type` (a product kind), the bare
    // fiber's `element_type` (a scalar one). Range-safe : the non-matching member is never named
    // (a `std::conditional_t` on the product-ness would name both, and the fiber has no
    // `kind_type`).
    template<typename Topo, typename = void> struct topology_kind_of
    {
      using type = typename Topo::element_type;
    };
    template<typename Topo> struct topology_kind_of<Topo, std::void_t<typename Topo::kind_type>>
    {
      using type = typename Topo::kind_type;
    };
    template<typename Topo> using topology_kind_of_t = typename topology_kind_of<Topo>::type;

    // The row-major flatten of a borrowed (possibly nested) initializer list into the bare fiber
    // : a uniform list is the table's elements in source order, the shared `pos` pacing the
    // recursion (the list's rectangularity was validated when its shape was derived).
    template<typename E, typename V>
    void il_fill_flat(V* out, std::size_t& pos, std::initializer_list<E> const& il)
    {
      if constexpr(is_initializer_list_v<E>)
        for(auto const& sub: il) il_fill_flat(out, pos, sub);
      else
        for(auto const& v: il) out[ pos++ ] = v;
    }

    // The slot of the flat index `k` under a free embedding : the mixed-radix digits of `k`
    // over the shape's flat extents (the last axis the fastest — the initializer list's nesting
    // order) dotted with the stride, the slot of the walk position `unrank(k)`. Peels the LAST
    // axis at each level : `k = c + e * k'` carries `slot(k) = c * s + slot(k')`. The callers
    // pass the operands FLATTENED (a `kwk::stride` is a product, not a bare extent run) and
    // hoist that flatten out of the per-element walk, and every integral leaf widens to the
    // position domain before the fold (the `positioned_dot` idiom) : a dynamic (wildcard) step
    // resolves to 0 exactly as the read paths handle it — the builder's embedding gate rejects
    // it where it collides (an axis of extent above one), and the remaining extent-one case
    // contributes nothing to the slot.
    template<std::size_t depth, typename Sl, typename Fl>
    constexpr kwk::config::position_type
    strided_slot_rec(std::size_t k, Sl const& sl, Fl const& fl, kwk::config::position_type acc)
    {
      if constexpr(depth == kumi::size_v<Fl>) return acc;
      else
      {
        constexpr std::size_t i = kumi::size_v<Fl> - 1 - depth;
        auto const            e = static_cast<std::size_t>(kumi::get<i>(fl));
        auto const            s = static_cast<kwk::config::position_type>(kumi::get<i>(sl));
        return strided_slot_rec<depth + 1>(
            k / e, sl, fl, acc + static_cast<kwk::config::position_type>(k % e) * s);
      }
    }

    // The strided twin of `il_fill_flat` : each element of the flattened walk lands in the slot
    // of its walk position under the free embedding (a gapped stride scatters the walk, a
    // compact one addresses it sequentially).
    template<typename E, typename V, typename Stride, typename Flat>
    void il_fill_flat_scatter(V*                              out,
                              std::size_t&                    pos,
                              Stride const&                   stride,
                              Flat const&                     flat,
                              std::initializer_list<E> const& il)
    {
      if constexpr(is_initializer_list_v<E>)
        for(auto const& sub: il) il_fill_flat_scatter(out, pos, stride, flat, sub);
      else
      {
        auto const sl = kumi::flatten_all(stride);
        auto const fl = kumi::flatten_all(flat);
        for(auto const& v: il)
          out[ strided_slot_rec<0>(pos++, sl, fl, kwk::config::position_type {0}) ] = v;
      }
    }

    // Field `I`'s fiber, walked from the I-th inner sub-list of a product list through the
    // bundle's per-leaf address (the layout is a property of the space, never of the fill).
    template<std::size_t I,
             typename V,
             typename ByteBase,
             typename Bundle,
             typename Axes,
             concepts::shape Shp>
    void il_fill_field(ByteBase*                       base,
                       Bundle&                         bundle,
                       Axes const&                     ax,
                       Shp const&                      shp,
                       std::initializer_list<V> const& il)
    {
      std::size_t pos = 0;
      for(auto const& v: il)
      {
        bundle.template get<I>(base, pos, ax, shp) = v;
        ++pos;
      }
    }

    // The strided twin of `il_fill_field` : field `I`'s fiber, walked from the I-th inner
    // sub-list of a product list, each element landing in the slot of its walk position under
    // the free embedding.
    template<std::size_t I,
             typename V,
             typename ByteBase,
             typename Bundle,
             typename Axes,
             concepts::shape Shp,
             typename Stride,
             typename Flat>
    void il_fill_field_scatter(ByteBase*                       base,
                               Bundle&                         bundle,
                               Axes const&                     ax,
                               Shp const&                      shp,
                               Stride const&                   stride,
                               Flat const&                     flat,
                               std::initializer_list<V> const& il)
    {
      auto const  sl  = kumi::flatten_all(stride);
      auto const  fl  = kumi::flatten_all(flat);
      std::size_t pos = 0;
      for(auto const& v: il)
        bundle.template get<I>(
            base, strided_slot_rec<0>(pos++, sl, fl, kwk::config::position_type {0}), ax, shp) = v;
    }
  } // namespace __

  //====================================================================================================================
  /**
    @ingroup memory
    @brief Fill every cell of a collection with a value.

    Iterates the collection's n-dimensional shape and assigns `value` through the collection's
    position operator, so any collection (uniform flat space, tiled/nested space, product space
    via tuple-assignment in the acyclic leaf case) is filled uniformly.

    ## Example:
    @include doc/memory.cpp
  **/
  //====================================================================================================================
  struct fill_t
  {
    template<kwk::concepts::collection InOut, typename T>
    constexpr void operator()(InOut& io, T const& value) const noexcept
    {
      kwk::__::for_each([ & ](auto... idxs) { io[ idxs... ] = value; }, io->shape());
    }

    //================================================================================================================
    // The FRESH-REGION fill : the one fill of a freshly-owned region from a source — the
    // source's OWN kind selects the fill, the destination's layout never does (the write goes
    // through the bundle's per-leaf address over the space's axes, so flat SoA, interleaved AoS
    // and blocked fill the same way) :
    //   + an initializer list (no layout, no borrowable region) — each inner sub-list fills its
    //     own leaf's fiber, a uniform list the bare fiber;
    //   + a product memory source (a per-field pointer product or a pointer to records — no
    //     borrowable kiwaku layout) — every leaf is read from the source and written through the
    //     bundle's per-leaf address;
    //   + a uniform memory source (a single contiguous fiber) — the source's bytes are the
    //     table's bytes, copied raw (a shifted / quantized / associative read resolves after the
    //     fill), const-aware (a const kind's constness lands in the fiber, the blob is always
    //     writable, so the bytes copy either way);
    //   + a product collection (the flat double readout — each leaf read from the source's own
    //     topology at the rebase offset, written through the destination bundle's per-leaf
    //     address) : layout-agnostic on BOTH sides, correct for any (re-)tiling — the one fill a
    //     blocked source needs (a position copy through the source's own view would
    //     mis-address a BLOCKED layout : the re-based view re-derives its axes over the merged
    //     shape, and a blocked per-leaf byte address is not linear in the flat record index);
    //   + a function-backed source (the packed callable's generator, read at each flat index) —
    //     accessor-independent for every pipeline, because the table carries the source's
    //     pipeline and reads through it, so slot `f` holds `gen(f)` and a read at a position
    //     `p` resolves `pipeline(p)` into the very slot the source's view would call.
    //
    // The SPACE'S STRIDE is the flat embedding of its positions. The SEQUENTIAL path — source
    // element `k` in flat slot `k`, a uniform fiber one raw copy — is valid only when the
    // embedding IS the canonical walk. A NON-canonical stride (gapped — the cosize exceeds the
    // count — or bijective, a transposition) names the SLOTS, not the order : the fill
    // iterates the shape's positions, reads each source element in the source's own walk (the
    // canonical stride of the shape over the space's storage order — the element order every
    // source walks), and scatters it to the position's slot `dot(p, stride)`. Every position a
    // read resolves then holds source data, and the read (which resolves positions through the
    // space's stride) sees the very element the walk read.
    //
    // The destination's kind is read off the TOPOLOGY (the bundle's `kind_type`, the bare
    // fiber's `element_type`) : the caller threads no kind argument.
    //================================================================================================================
    template<typename Storage,
             typename Bundle,
             typename Axes,
             concepts::shape Shp,
             typename Stride,
             typename Canon,
             typename Src>
    constexpr void operator()(Storage&                   storage,
                              Bundle&                    bundle,
                              Axes const&                ax,
                              Shp const&                 shp,
                              Stride const&              stride,
                              Canon const&               canon,
                              Src const&                 src,
                              kwk::config::position_type off) const
    {
      using E          = __::topology_kind_of_t<Bundle>;
      // The shape's position count the source paces (one source element per position).
      auto const count = static_cast<kwk::config::position_type>(shp.size());
      // The SEQUENTIAL path is valid only when the embedding IS the canonical walk (the slot of
      // walk index k is k) : a NON-canonical stride scatters, whether gapped (the cosize
      // exceeds the count — the free embedding names the SLOTS, not the order) or bijective
      // (a transposition, the cosize still equals the count — the flat copy would silently
      // permute the source). The scatter iterates the shape's positions, reads each source
      // element in the source's own walk (the canonical stride of the shape over the space's
      // storage order — the element order every source walks) and scatters it to the
      // position's slot `dot(p, stride)`. Every position a read resolves then holds source
      // data, and the read (which resolves positions through the space's stride) sees the very
      // element the walk read. A runtime fact : a dynamic stride decides it at construction.
      if(stride != canon)
      {
        auto const flat = kumi::flatten_all(shp);
        if constexpr(__::is_initializer_list_source_v<Src>)
        {
          // The initializer list's walk IS the canonical walk (its nested rectangularity was
          // validated when its shape was derived), so the strided twins of the sequential
          // walkers pace the same walk and scatter each element to its strided slot.
          if constexpr(kumi::concepts::product_type<E>)
            [ & ]<std::size_t... I>(std::index_sequence<I...>)
            {
              (__::il_fill_field_scatter<I>(
                   storage.data(), bundle, ax, shp, stride, flat, src.list_.begin()[ I ]),
               ...);
            }(std::make_index_sequence<kumi::size_v<E>> {});
          else
          {
            std::size_t pos = 0;
            __::il_fill_flat_scatter(
                reinterpret_cast<E*>(storage.data()), pos, stride, flat, src.list_);
          }
        }
        else if constexpr(requires { src(kwk::config::position_type {0}); })
        {
          // The generator is a function of the FLAT SLOT : slot `f` holds `gen(f)` (the slot
          // the read at the position resolves, the invariant a plain function-backed space
          // keeps). No stable face invariant to hoist — the callable is read per slot.
          __::for_each(
              [ & ](auto... idxs)
              {
                auto const pos  = kumi::tuple {idxs...};
                auto const slot = __::positioned_dot(pos, stride);
                if constexpr(kumi::concepts::product_type<E>)
                {
                  auto const vals =
                      kwk::__::leafs_of<E>(src(static_cast<kwk::config::position_type>(slot)));
                  kumi::for_each([](auto& d_ref, auto const& s_v) { d_ref = s_v; },
                                 bundle.leaf_refs(storage.data(), slot, ax, shp),
                                 vals);
                }
                else
                  bundle(storage.data(), slot, ax, shp) =
                      src(static_cast<kwk::config::position_type>(slot));
              },
              shp);
        }
        else if constexpr(__::is_collection_source_option<Src>)
        {
          // The flat double readout, scattered : each leaf is read from the source's own
          // topology (its per-leaf origin, its axes and shape) at the canonical-walk index
          // `srcidx` anchored at the rebase offset, and written to the position's strided
          // slot. The source's face invariants are stable for the fill's duration, so they
          // are hoisted out of the position loop.
          auto const& s_topo = src.collection()->topology();
          auto const& s_ax   = src.collection()->axes();
          auto const& s_shp  = src.collection()->shape();
          auto* const s_base = source_pointer(src);
          __::for_each(
              [ & ](auto... idxs)
              {
                auto const pos    = kumi::tuple {idxs...};
                auto const slot   = __::positioned_dot(pos, stride);
                auto const srcidx = __::positioned_dot(pos, canon);
                kumi::for_each([](auto& d_ref, auto const& s_ref) { d_ref = s_ref; },
                               bundle.leaf_refs(storage.data(), slot, ax, shp),
                               s_topo.leaf_refs(s_base, off + srcidx, s_ax, s_shp));
              },
              shp);
        }
        else
        {
          // A memory source : a per-field pointer product (separated allocations) or a single
          // pointer to records (AoS) for a product kind, one contiguous fiber for a uniform
          // one. The face invariants (the pointer, and the flattened / record view of it) are
          // stable for the fill's duration, so they are hoisted out of the position loop.
          auto const sp = source_pointer(src);
          if constexpr(kumi::concepts::product_type<E>)
          {
            if constexpr(kumi::concepts::product_type<std::remove_cvref_t<decltype(sp)>>)
            {
              // A fiber-bundle source : one pointer per flattened leaf, the per-leaf reads
              // paired with the destination's leaf references by the kumi for_each.
              auto const lsrc = kumi::flatten_all(sp);
              __::for_each(
                  [ & ](auto... idxs)
                  {
                    auto const pos    = kumi::tuple {idxs...};
                    auto const slot   = __::positioned_dot(pos, stride);
                    auto const srcidx = __::positioned_dot(pos, canon);
                    auto const srcs = kumi::map([ & ](auto const* p) { return p[ srcidx ]; }, lsrc);
                    kumi::for_each([](auto& d_ref, auto const& s_v) { d_ref = s_v; },
                                   bundle.leaf_refs(storage.data(), slot, ax, shp),
                                   srcs);
                  },
                  shp);
            }
            else
            {
              // An array-of-structures source : the record is read as its C++ aggregate and
              // transposed across every flattened leaf.
              using record_t          = std::remove_pointer_t<std::remove_cvref_t<decltype(sp)>>;
              auto const* src_records = reinterpret_cast<record_t const*>(sp);
              __::for_each(
                  [ & ](auto... idxs)
                  {
                    auto const pos    = kumi::tuple {idxs...};
                    auto const slot   = __::positioned_dot(pos, stride);
                    auto const srcidx = __::positioned_dot(pos, canon);
                    auto const leaves = kwk::__::leafs_of<E>(src_records[ srcidx ]);
                    kumi::for_each([](auto& d_ref, auto const& s_v) { d_ref = s_v; },
                                   bundle.leaf_refs(storage.data(), slot, ax, shp),
                                   leaves);
                  },
                  shp);
            }
          }
          else
          {
            // One element at a strided offset : the raw byte copy. The source pointer is an
            // element pointer for a memory source but a BYTE pointer for a collection source,
            // so the source offset is taken in BYTES (`srcidx * sizeof(E)`) — correct for
            // either. A const element kind's constness lands in the fiber, the fresh region is
            // always writable.
            __::for_each(
                [ & ](auto... idxs)
                {
                  auto const pos    = kumi::tuple {idxs...};
                  auto const slot   = __::positioned_dot(pos, stride);
                  auto const srcidx = __::positioned_dot(pos, canon);
                  std::memcpy(reinterpret_cast<std::byte*>(storage.data()) + slot * sizeof(E),
                              reinterpret_cast<std::byte const*>(sp) + srcidx * sizeof(E),
                              sizeof(E));
                },
                shp);
          }
        }
        return;
      }
      if constexpr(__::is_initializer_list_source_v<Src>)
      {
        // Each inner sub-list fills its own leaf's fiber through the bundle's per-leaf address,
        // so every layout (flat SoA, interleaved AoS, nested) fills the same way.
        if constexpr(kumi::concepts::product_type<E>)
          [ & ]<std::size_t... I>(std::index_sequence<I...>)
          {
            (__::il_fill_field<I>(storage.data(), bundle, ax, shp, src.list_.begin()[ I ]), ...);
          }(std::make_index_sequence<kumi::size_v<E>> {});
        else
        {
          std::size_t pos = 0;
          __::il_fill_flat(reinterpret_cast<E*>(storage.data()), pos, src.list_);
        }
      }
      else if constexpr(requires { src(kwk::config::position_type {0}); })
      {
        // The callable is read at each flat index (its own offset already re-based into the
        // packed callable) and written through the bundle's per-leaf address. A uniform kind
        // writes straight through the bare fiber. Checked before the collection discriminator
        // (a generator is the one source face that is not a bag slot option, and the
        // discriminator names the slot's `identifier_type`).
        if constexpr(kumi::concepts::product_type<E>)
          for(kwk::config::position_type k = 0; k < count; ++k)
          {
            auto const vals = kwk::__::leafs_of<E>(src(k));
            kumi::for_each([](auto& d_ref, auto const& s_v) { d_ref = s_v; },
                           bundle.leaf_refs(storage.data(), k, ax, shp),
                           vals);
          }
        else
          for(kwk::config::position_type k = 0; k < count; ++k)
            bundle(storage.data(), k, ax, shp) = src(k);
      }
      else if constexpr(__::is_collection_source_option<Src>)
      {
        // The flat double readout : each leaf is read from the source's own topology (its
        // per-leaf origin, its axes and shape) at the flat index anchored at the rebase offset,
        // and written through the destination bundle's per-leaf address.
        auto const& s_topo = src.collection()->topology();
        auto const& s_ax   = src.collection()->axes();
        auto const& s_shp  = src.collection()->shape();
        auto* const s_base = source_pointer(src);
        for(kwk::config::position_type k = 0; k < count; ++k)
        {
          kumi::for_each([](auto& d_ref, auto const& s_ref) { d_ref = s_ref; },
                         bundle.leaf_refs(storage.data(), k, ax, shp),
                         s_topo.leaf_refs(s_base, off + k, s_ax, s_shp));
        }
      }
      else
      {
        // A memory source : a per-field pointer product (separated allocations) or a single
        // pointer to records (AoS) for a product kind, one contiguous fiber for a uniform one.
        // Neither is a borrowable kiwaku layout — a record pointer names the C++ aggregate, and
        // no storage order reproduces it for a nested kind over a nested shape — so the fill is
        // direct.
        auto const sp = source_pointer(src);
        if constexpr(kumi::concepts::product_type<E>)
        {
          if constexpr(kumi::concepts::product_type<std::remove_cvref_t<decltype(sp)>>)
          {
            // A fiber-bundle source : one pointer per flattened leaf, the per-leaf reads paired
            // with the destination's leaf references by the kumi for_each.
            auto const lsrc = kumi::flatten_all(sp);
            for(kwk::config::position_type k = 0; k < count; ++k)
            {
              auto const srcs = kumi::map([ & ](auto const* p) { return p[ k ]; }, lsrc);
              kumi::for_each([](auto& d_ref, auto const& s_v) { d_ref = s_v; },
                             bundle.leaf_refs(storage.data(), k, ax, shp),
                             srcs);
            }
          }
          else
          {
            // An array-of-structures source : the record is read as its C++ aggregate and
            // transposed across every flattened leaf, the leaf values paired with the
            // destination's leaf references by the kumi for_each.
            using record_t          = std::remove_pointer_t<std::remove_cvref_t<decltype(sp)>>;
            auto const* src_records = reinterpret_cast<record_t const*>(sp);
            for(kwk::config::position_type k = 0; k < count; ++k)
            {
              auto const leaves = kwk::__::leafs_of<E>(src_records[ k ]);
              kumi::for_each([](auto& d_ref, auto const& s_v) { d_ref = s_v; },
                             bundle.leaf_refs(storage.data(), k, ax, shp),
                             leaves);
            }
          }
        }
        else std::memcpy(storage.data(), sp, ax.template region_bytes<Shp>(count));
      }
    }
  } inline constexpr fill {};
}
