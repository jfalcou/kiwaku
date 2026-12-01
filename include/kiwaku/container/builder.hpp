//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/memory/algorithms/fill.hpp>
#include <kiwaku/memory/blob.hpp>
#include <kiwaku/utility/layout.hpp>
#include <kiwaku/utility/layout/axes.hpp>
#include <kiwaku/utility/accessor.hpp>
#include <kiwaku/utility/topology.hpp>
#include <kiwaku/detail/product_type.hpp>
#include <kiwaku/detail/type_traits.hpp>
#include <kiwaku/fwd.hpp>
#include <kiwaku/container/collection.hpp>
#include <kiwaku/container/collection_route.hpp>
#include <kiwaku/settings/options.hpp>
#include <kiwaku/settings/kind.hpp>
#include <kiwaku/settings/source.hpp>
#include <kiwaku/settings/source/collection_source.hpp>
#include <kiwaku/settings/allocator.hpp>
#include <kiwaku/settings/layout.hpp>
#include <kiwaku/settings/accessor.hpp>
#include <kiwaku/settings/base_index.hpp>

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>

namespace kwk
{
  template<typename... Ts>
  using as_alignment = std::integral_constant<std::size_t, kumi::_::max(alignof(Ts)...)>;

  template<typename T> inline constexpr std::size_t get_alignment = alignof(T);

  template<kumi::concepts::product_type T>
  inline constexpr std::size_t get_alignment<T> = kumi::apply_traits_t<as_alignment, T> {};

  namespace __
  {
    // A source's kind : its `element_type` — a collection source (whose element_type is the
    // collection itself) folds off the collection's `value_type` (GCC 16 type/value-mismatch trap).
    struct source_kind_fn
    {
      template<typename T> constexpr auto operator()(T&&) const noexcept
      {
        using opt_t = std::remove_cvref_t<T>;
        if constexpr(is_collection_source_option<opt_t>)
        {
          using coll_t = std::remove_cv_t<typename opt_t::element_type>;
          using elem_t = typename coll_t::value_type;
          return kwk::as<elem_t>();
        }
        else
        {
          return kwk::as<typename opt_t::element_type>();
        }
      }
    } inline constexpr source_kind;

    // Product (SoA) as-written shape : the leading axis is the field count — drop it to recover
    // the record space each field's fiber extends over.
    constexpr auto drop_field_axis = [](auto const& as_written)
    { return kwk::as_shape(kumi::pop_front(as_written.self())); };

    // A borrowed field pointer must sit exactly at the first pointer + its bundle offset : one
    // canonical region only.
    template<typename Bundle, kumi::concepts::product_type Pointers>
    static constexpr void check_pointer_source(Bundle const& bundle, Pointers const& pointers)
    {
      auto const p0     = reinterpret_cast<std::byte const*>(kumi::get<0>(pointers));
      bool const misfit = [ & ]<std::size_t... I>(std::index_sequence<I...>)
      {
        return ((reinterpret_cast<std::byte const*>(kumi::get<I>(pointers)) !=
                 p0 + static_cast<std::ptrdiff_t>(bundle.template offset<I>())) ||
                ...);
      }(std::make_index_sequence<kumi::size_v<Pointers>> {});
      if(misfit)
        KWK_ERROR("[KWK] - a borrowed view over a per-field pointer source requires one canonical "
                  "region : every field's pointer must sit at the first field's address plus its "
                  "bundle offset (separated allocations need an owning table)");
    }

    // The owning blob an allocator names : its `element_type` is the allocator, the region
    // fresh at the bag's byte size.
    struct owning_blob_fn
    {
      std::size_t                         byte_size;
      template<typename O> constexpr auto operator()(O const&) const
      {
        using A = std::remove_cvref_t<O>::element_type;
        return kwk::blob<A> {A {}, byte_size};
      }
    };

    // Owning region for a space without an allocator : stack when the geometry is fully static,
    // heap otherwise. The stack is sized by the stride's COSIZE over the shape (a free embedding
    // spans the cosize flat elements, not the shape's count).
    template<typename E, kwk::concepts::shape Shp, kwk::concepts::stride Stride, typename Order>
    struct own_region_fn
    {
      std::size_t    byte_size;
      constexpr auto operator()() const
      {
        if constexpr(kwk::concepts::fully_static<Stride> && kwk::concepts::fully_static<Shp>)
        {
          using A = kwk::stack_allocator<kwk::region_bytes<E, Order, Shp>(
                                             static_cast<kwk::config::position_type>(
                                                 Stride {}.cosize(Shp {}))),
                                         get_alignment<E>>;
          return kwk::blob<A> {};
        }
        else return kwk::blob<kwk::heap_allocator> {kwk::heap_allocator {}, byte_size};
      }
    };

    // Borrowed region : a `shallow_blob` at the source's pointer — a product anchors at its first
    // field, the pointee's constness selects the writability.
    struct borrowed_blob_fn
    {
      template<typename S> constexpr auto operator()(S const& s) const
      {
        auto const pointers = source_pointer(s);
        if constexpr(kumi::concepts::product_type<std::remove_cvref_t<decltype(pointers)>>)
        {
          auto* const p0 = kumi::get<0>(pointers);
          if constexpr(std::is_const_v<std::remove_pointer_t<decltype(p0)>>)
            return kwk::blob<kwk::shallow_blob<false>> {reinterpret_cast<std::byte const*>(p0)};
          else return kwk::blob<kwk::shallow_blob<true>> {reinterpret_cast<std::byte*>(p0)};
        }
        else
        {
          auto* const p = pointers;
          if constexpr(std::is_const_v<std::remove_pointer_t<decltype(p)>>)
            return kwk::blob<kwk::shallow_blob<false>> {reinterpret_cast<std::byte const*>(p)};
          else return kwk::blob<kwk::shallow_blob<true>> {reinterpret_cast<std::byte*>(p)};
        }
      }
    } inline constexpr borrowed_blob;

    // The owning region's heap fallback, lifted lazily over the borrowed region the source lends.
    struct heap_region_fn
    {
      std::size_t    byte_size;
      constexpr auto operator()() const
      {
        return kwk::blob<kwk::heap_allocator> {kwk::heap_allocator {}, byte_size};
      }
    };

    // Storage backend : an explicit allocator -> a fresh owning region ; a memory-backed source
    // -> a borrowed blob ; neither -> a fresh owning region (stack when fully static, heap
    // otherwise). A function-backed space never reaches here.
    template<typename E,
             kwk::concepts::shape  Shp,
             kwk::concepts::stride Stride,
             typename Order,
             typename Bag>
    static constexpr auto make_storage(Bag const& bag, std::size_t byte_size)
    {
      constexpr bool owns_region = owns_region_of<Bag>;

      if constexpr(owns_region)
        return get<kwk::allocator>(bag)
            .transform(owning_blob_fn {byte_size})
            .or_else(own_region_fn<E, Shp, Stride, Order> {byte_size})
            .value;
      else
        return get<kwk::source>(bag)
            .transform(borrowed_blob)
            // `or_else`, not `value_or` : a `value_or` argument is materialized in all cases —
            // a heap allocation even when a borrowed view never owns one.
            .or_else(heap_region_fn {byte_size})
            .value;
    }

    // Base carrier of a `base_index` : a nonzero origin names its `base_t<N>` stage, 0 contributes
    // nothing (`n` is a plain local — a dependent nested name may not sit in a template argument
    // list).
    struct base_carrier_fn
    {
      template<typename B> constexpr auto operator()(B const& b) const
      {
        using opt_t             = std::remove_cvref_t<decltype(b)>;
        constexpr std::size_t n = opt_t::value;
        if constexpr(n != 0) return kumi::tuple {kwk::__::base_t<n> {}};
        else return kumi::tuple<> {};
      }
    } inline constexpr base_carrier;

    // The view : a `kwk::pipeline` of the bag's addressing stages — continuous quantizer (when
    // carried), boundary rule verbatim, traversal sink (explicit `kwk::traversal` ?: affine dot) ;
    // absent stages contribute the empty tuple.
    template<typename Bag> static constexpr auto make_view_accessor(Bag const& bag)
    {
      // The addressing origin : `base_index` (0-based default) as the pipeline's base carrier.
      auto const base =
          get<kwk::base_index>(bag).transform(base_carrier).value_or(kumi::tuple<> {});

      // The terminal sink : the explicit `kwk::traversal` (a parametric morton/hilbert reads the
      // shape, never the stride) ?: the affine (pos, stride) dot product, the default of an
      // indexable collection.
      auto const sink  = get<kwk::traversal>(bag).value_or(kwk::affine);

      auto const chain = kumi::cat(get<kwk::continuous>(bag).as_tuple(),
                                   get<kwk::boundary>(bag).as_tuple(),
                                   kumi::tuple {sink},
                                   base);
      return kumi::apply(
          [](auto&&... s)
          { return kwk::pipeline<std::remove_cvref_t<decltype(s)>...>(KWK_FWD(s)...); },
          chain);
    }

    // A table over a collection : a fresh owning region + the source's carried pipeline — the one
    // pack route that fills a fresh region from a collection callable.
    template<typename Bag>
    inline constexpr bool collection_table_of =
        owns_region_of<Bag> && decltype(get<__::pipeline>(std::declval<Bag const&>()))::has_value;

    // IL-source shape check : a product list's leading axis is its field count, its inner lists
    // must fit the requested shape's element COUNT, not its literal form (the fill is
    // layout-agnostic) — fires where an explicit shape is present (`Explicit::has_value`).
    template<typename Element, typename Explicit> struct il_shape_check_fn
    {
      Explicit                            explicit_shp;

      template<typename S> constexpr auto operator()(S const& s) const
      {
        using src_t = std::remove_cvref_t<decltype(s)>;
        if constexpr(is_initializer_list_source_v<src_t>)
        {
          auto const as_written = shape_of(s);
          if constexpr(kumi::concepts::product_type<Element>)
            if(kumi::get<0>(as_written.self()) != kumi::size_v<Element>)
              KWK_ERROR("[KWK] - initializer-list source field count must match the product kind");
          if constexpr(Explicit::has_value)
          {
            bool const fit = kumi::concepts::product_type<Element>
                                 ? drop_field_axis(as_written).size() == explicit_shp.value.size()
                                 : as_written == explicit_shp.value;
            if(!fit) KWK_ERROR("[KWK] - initializer-list source must match the requested shape");
          }
        }
        return s;
      }
    };

    // A step is a count of flat elements, non-negative by definition ; a wildcard step carries no
    // sign (it resolves to 0 — its collision, if any, is the injectivity gate's).
    template<typename Stride> constexpr bool has_negative_step(Stride const& stride)
    {
      return kumi::any_of(kumi::flatten_all(stride),
                          [](auto const& leaf)
                          {
                            using L = std::remove_cvref_t<decltype(leaf)>;
                            if constexpr(kwk::is_wildcard_v<L>) return false;
                            else return static_cast<std::int64_t>(leaf) < 0;
                          });
    }

    // The embedding's cosize in the SIGNED 64-bit domain : 1 + sum_i (extent_i - 1) * step_i per
    // flat axis (leaves widened to signed 64-bit), so a wide span cannot wrap the 32-bit layout
    // geometry. Valid iff [0, INT_MAX].
    template<typename Shp, typename Stride>
    constexpr std::int64_t embedding_cosize(Shp const& shp, Stride const& stride)
    {
      auto const widen = [](auto v)
      {
        using V = std::remove_cvref_t<decltype(v)>;
        if constexpr(kwk::is_wildcard_v<V>) return std::int64_t {0};
        else return static_cast<std::int64_t>(v);
      };
      // One term, clamped : only `em1 > 0 && s > INT64_MAX / em1` leaves the domain (the
      // `em1 == -1` empty-axis case is exactly `-s`, and the overflow test would divide
      // `INT64_MIN / -1`).
      auto const prod = [](std::int64_t e, std::int64_t s)
      {
        auto const em1 = e - 1;
        if(em1 > 0 && s > std::numeric_limits<std::int64_t>::max() / em1)
          return std::numeric_limits<std::int64_t>::max();
        return em1 * s;
      };
      // The accumulator, clamped : a partial sum past the signed 64-bit domain caps at its sign.
      auto const sum = [](std::int64_t acc, std::int64_t term)
      {
        if(term > 0 && acc > std::numeric_limits<std::int64_t>::max() - term)
          return std::numeric_limits<std::int64_t>::max();
        if(term < 0 && acc < std::numeric_limits<std::int64_t>::min() - term)
          return std::numeric_limits<std::int64_t>::min();
        return acc + term;
      };
      return kumi::inner_product(kumi::map(widen, kumi::flatten_all(shp)),
                                 kumi::map(widen, kumi::flatten_all(stride)),
                                 std::int64_t {1},
                                 sum,
                                 prod);
    }

    // Cosize in the layout's 32-bit `size_type` domain : [0, size_type max].
    constexpr bool embedding_cosize_in_domain(std::int64_t cosize)
    {
      return cosize >= 0 && cosize <= static_cast<std::int64_t>(
                                          std::numeric_limits<kwk::config::size_type>::max());
    }

    // The readout fit of the resolved stride over a source naming an element extent : a BORROWED
    // view's cosize over the merged shape must not run past the borrowed bytes ; an OWNING table
    // sizes its region by that cosize, so the extent only has to carry the shape's element count.
    template<bool OwnsRegion, typename Shp, typename Stride> struct stride_fit_fn
    {
      Shp                                 shp;
      Stride                              stride;

      template<typename S> constexpr auto operator()(S const& s) const
      {
        using src_t           = std::remove_cvref_t<decltype(s)>;
        auto const required   = OwnsRegion
                                    ? static_cast<kwk::config::position_type>(shp.size())
                                    : static_cast<kwk::config::position_type>(stride.cosize(shp));
        auto const fit_extent = [ & ](std::size_t extent)
        {
          if(required > static_cast<kwk::config::position_type>(extent))
            KWK_ERROR(OwnsRegion
                          ? "[KWK] - the source's region does not carry the shape's element count"
                          : "[KWK] - the stride's cosize over the shape runs past the source's "
                            "region");
        };
        if constexpr(requires { s.size(); }) fit_extent(s.size());
        else if constexpr(requires { src_t::size; }) fit_extent(src_t::size);
        return s;
      }
    };

    // One-value-source gate : an owning table holds ONE value source — a byte region and a
    // packed callable are two (a contradiction, not a precedence).
    struct single_value_source_fn
    {
      template<typename G> constexpr auto operator()(G const& g) const
      {
        KWK_ERROR(
            "[KWK] - a table owns one value source : a byte region and a callable are two "
            "(a function-backed table names its source, a region-backed one its byte region)");
        return g;
      }
    } inline constexpr single_value_source;

    // The borrowed product view's pointer gate : one canonical region anchored at the first field
    // (an owning table's fill copies each fiber, so its pointers may live anywhere).
    template<typename Bundle> struct pointer_source_gate_fn
    {
      Bundle&                             bundle;

      template<typename S> constexpr auto operator()(S const& s) const
      {
        auto const pointers = source_pointer(s);
        if constexpr(kumi::concepts::product_type<std::remove_cvref_t<decltype(pointers)>>)
          check_pointer_source(bundle, pointers);
        return s;
      }
    };

    // Re-based space : carries the parent's topology, so its region is never owned — byte size 0.
    struct zero_bytes_fn
    {
      template<typename T> constexpr auto operator()(T const&) const { return std::size_t {0}; }
    } inline constexpr zero_bytes;

    // Fresh-region fill over a memory-backed source : the source's own kind selects the
    // `kwk::fill`, the rebase offset anchors the readout, the space's stride drives the placement.
    template<typename Storage,
             typename Bundle,
             typename Axes,
             typename Shp,
             typename Stride,
             typename Canon>
    struct fill_source_fn
    {
      Storage&                            storage;
      Bundle&                             bundle;
      Axes                                space_axes;
      Shp                                 shp;
      Stride                              stride;
      Canon                               canon;
      kwk::config::position_type          off;

      template<typename S> constexpr auto operator()(S const& s) const
      {
        kwk::fill(storage, bundle, space_axes, shp, stride, canon, s, off);
        return s;
      }
    };

    // A table over a function-backed collection : the flat fill of the source's packed generator
    // at offset 0, paced by the space's stride (slot `f` holds `gen(f)`).
    template<typename Storage,
             typename Bundle,
             typename Axes,
             typename Shp,
             typename Stride,
             typename Canon>
    struct fill_generator_fn
    {
      Storage&                            storage;
      Bundle&                             bundle;
      Axes                                space_axes;
      Shp                                 shp;
      Stride                              stride;
      Canon                               canon;

      template<typename G> constexpr auto operator()(G const& g) const
      {
        kwk::fill(storage, bundle, space_axes, shp, stride, canon, g.generator(), 0);
        return g;
      }
    };

    struct builder_t
    {
      // One option bag -> one collection : take the source's properties, gate the user's options,
      // assemble (`derive_layout` then `make_pack`). A collection source takes its components off
      // the collection's public interface ; a PARAMETRIC rebase is refused (SFINAE-soft).
      template<typename Bag>
        requires(!parametric_rebase<Bag>)
      static constexpr auto operator()(Bag const& bag)
      {
        if constexpr(bag_holds_collection<Bag>)
        {
          // `collection()` returns `C&` : bind a plain lvalue reference — a `const&` would add
          // constness and re-point a read-only borrow.
          auto& col = get<kwk::source>(bag).value.collection();
          check_collection_source(col, bag);
          auto merged = right_merge(collection_bag(col, bag), strip_fields<source_id>(bag));
          return make_pack(derive_layout(merged));
        }
        else
        {
          return make_pack(derive_layout(bag));
        }
      }

      // The layout phase : fold the four missing layout slots — kind, shape, storage order,
      // stride — each an explicit setting first, then the slot's own fallback.
      template<typename Bag> static constexpr auto derive_layout(Bag const& bag)
      {
        // Kind : explicit `kwk::as<K>` ?: source element_type ?: callable return type ?: real64.
        auto src      = get<kwk::source>(bag);
        auto gen_opt  = get<kwk::callable>(bag);
        auto src_kind = src.transform(source_kind);
        // The callable's `value_type` member as a kind.
        auto gen_kind = gen_opt.transform(
            [ & ](auto const& g)
            { return kwk::as<typename std::remove_cvref_t<decltype(g)>::value_type>(); });
        auto kind = get<kwk::kind>(bag).value_or(src_kind.value_or(gen_kind.value_or(kwk::real64)));

        using element_e             = typename decltype(kind)::element_type;
        constexpr bool is_product   = kumi::concepts::product_type<element_e>;

        // Shape : explicit `of_shape` ?: source ?: callable ?: the unknown single-element shape
        // (a product IL source drops its leading field axis).
        auto           explicit_shp = get<kwk::of_shape>(bag);
        auto           src_shape    = src.transform(
            [ & ](auto const& s)
            {
              auto as_written = shape_of(KWK_FWD(s));
              using src_t     = std::remove_cvref_t<decltype(s)>;
              if constexpr(is_initializer_list_source_v<src_t> && is_product)
                return drop_field_axis(as_written);
              else return as_written;
            });
        // The callable's `shape_of` lives in `kwk::__` (not in the option's ADL set) : qualified.
        auto gen_shape = gen_opt.transform([](auto const& g) { return kwk::__::shape_of(g); });

        auto shp =
            explicit_shp.value_or(src_shape.value_or(gen_shape.value_or(kwk::shape {kwk::_})));

        // An initializer-list source's shape is checked against the requested shape.
        src.transform(il_shape_check_fn<element_e, decltype(explicit_shp)> {explicit_shp});

        // Storage order : explicit `kwk::storage_order` ?: row-major. Never stored by the
        // collection : folded into the CARRIED axes and bundle (a collection view recovers it).
        auto order = get<kwk::storage_order>(bag).value_or(kwk::row_major_order);
        auto stride =
            get<kwk::of_stride>(bag).or_else([ & ] { return kwk::to_stride(shp, order); }).value;

        // An explicit `of_stride` is a free embedding : one step per FLAT shape dimension. A
        // static_assert in the builder body fires even in the factory's SFINAE context — a hard
        // error.
        using shp_t      = std::remove_cvref_t<decltype(shp)>;
        using stridetype = std::remove_cvref_t<decltype(stride)>;
        static_assert(kumi::size_v<kumi::result::flatten_all_t<shp_t>> ==
                          kumi::size_v<kumi::result::flatten_all_t<stridetype>>,
                      "[KWK] - an explicit of_stride must carry one step per shape dimension");

        constexpr bool explicit_of_stride =
            decltype(get<kwk::of_stride>(std::declval<Bag const&>()))::has_value;
        if constexpr(explicit_of_stride)
        {
          // Steps are non-negative counts of flat elements : a negative one names a slot before
          // the origin. Static fact : static_assert ; dynamic : KWK_ERROR. The derived canonical
          // stride is exempt (a product of extents).
          if constexpr(kwk::concepts::fully_static<stridetype>)
            static_assert(!has_negative_step(stridetype {}),
                          "[KWK] - an explicit of_stride step is a count of flat elements, not "
                          "a negative offset");
          else if(has_negative_step(stride))
            KWK_ERROR("[KWK] - an explicit of_stride step is a count of flat elements, not "
                      "a negative offset");

          // The cosize in the signed-64 domain, gated into the layout's size domain [0, INT_MAX] :
          // a wide span would wrap the 32-bit geometry and undersize the region, a negative one
          // (non-canonical stride over an empty extent) is not a function.
          auto const wide = embedding_cosize(shp, stride);
          if constexpr(kwk::concepts::fully_static<stridetype> &&
                       kwk::concepts::fully_static<shp_t>)
          {
            constexpr auto span = embedding_cosize(shp_t {}, stridetype {});
            static_assert(embedding_cosize_in_domain(span),
                          "[KWK] - an explicit of_stride's cosize over the shape leaves the "
                          "layout's size domain");
          }
          else if(!embedding_cosize_in_domain(wide))
            KWK_ERROR("[KWK] - an explicit of_stride's cosize over the shape leaves the "
                      "layout's size domain");

          // A free embedding is injective : no two positions share a slot (a collision makes the
          // fill's last write silently win). The canonical stride is a bijection, so only a
          // non-canonical embedding pays the occupancy walk.
          auto const canon = kwk::to_stride(shp, order);
          if(stride != canon)
          {
            // `wide` is in [0, INT_MAX] by the gate above : the byte-count cast can't truncate.
            std::size_t const bytes = static_cast<std::size_t>(wide);
            char* const       seen  = static_cast<char*>(std::malloc(bytes));
            if(!seen)
              KWK_ERROR("[KWK] - the embedding's occupancy check could not allocate its buffer");
            std::memset(seen, 0, bytes);
            bool collision = false;
            // The walk is noexcept (`for_each`) : the lambda flags a collision, the throw runs
            // outside it. Every slot lands in [0, cosize) by the gates above.
            for_each(
                [ & ](auto... idxs)
                {
                  auto const slot = positioned_dot(kumi::tuple {idxs...}, stride);
                  if(seen[ slot ]) collision = true;
                  else seen[ slot ] = 1;
                },
                shp);
            std::free(seen);
            if(collision)
              KWK_ERROR("[KWK] - an explicit of_stride must not place two positions in one slot");
          }
        }

        src.transform(stride_fit_fn<owns_region_of<Bag>, shp_t, stridetype> {shp, stride});

        // The folded slots as the layout bag, right-merged over the input.
        auto layout = kwk::options {kwk::kind          = kind,
                                    kwk::of_shape      = shp,
                                    kwk::of_stride     = stride,
                                    kwk::storage_order = order};
        return right_merge(bag, layout);
      }

      // The component pack : the single assembly of every space — the fixed slot pack (storage,
      // layout, bundle, axes, accessor, finder, callable, kind), empty markers where the space
      // carries none. The three carry-or-derive components take carried ?: derive.
      template<typename Bag> static constexpr auto make_pack(Bag const& bag)
      {
        using kind_t =
            std::remove_cvref_t<decltype(get<kwk::kind>(std::declval<Bag const&>()).value)>;
        using element_e = typename kind_t::element_type;
        using shapetype =
            std::remove_cvref_t<decltype(get<kwk::of_shape>(std::declval<Bag const&>()).value)>;
        using stridetype =
            std::remove_cvref_t<decltype(get<kwk::of_stride>(std::declval<Bag const&>()).value)>;
        using order_t = std::remove_cvref_t<
            decltype(get<kwk::storage_order>(std::declval<Bag const&>()).value)>;
        constexpr bool is_product  = kumi::concepts::product_type<element_e>;
        constexpr bool owns_region = owns_region_of<Bag>;
        // Function-backed : the callable IS the value sink — except a `collection_table_of`,
        // whose fresh region is the flat fill of the source's callable.
        constexpr bool function_backed =
            decltype(get<kwk::callable>(std::declval<Bag const&>()))::has_value &&
            !collection_table_of<Bag>;

        auto const src     = get<kwk::source>(bag);
        auto const gen_opt = get<kwk::callable>(bag);
        auto       shp     = get<kwk::of_shape>(bag).value;
        auto       stride  = get<kwk::of_stride>(bag).value;
        // The embedding's flat extent : stride.cosize(shp) — the span the topology and byte size
        // pace (a gapped free embedding spans more flat elements than the shape's count).
        auto const cosize  = static_cast<kwk::config::position_type>(stride.cosize(shp));
        auto const order   = get<kwk::storage_order>(bag).value;
        auto const canon   = kwk::to_stride(shp, order);

        // The accessor : a carried `__::pipeline` ?: the bag's addressing stages.
        auto       accessor =
            get<__::pipeline>(bag).or_else([ & ] { return make_view_accessor(bag); }).value;

        // A parametric read takes the curve's flat index straight as the region slot, so the
        // populated region must be the flat copy — only a canonical compact uniform table is.
        using accessor_t = std::remove_cvref_t<decltype(accessor)>;
        if constexpr(accessor_t::parametric_sink && owns_region &&
                     (decltype(src)::has_value ||
                      (collection_table_of<Bag> && decltype(gen_opt)::has_value)))
        {
          if constexpr(is_product)
            KWK_ERROR("[KWK] - a parametric product table cannot be populated : the per-leaf "
                      "fill is standard, the read is curve-ordered");
          else if(stride != canon)
            KWK_ERROR("[KWK] - a parametric table cannot be populated over a free embedding : the "
                      "fill scatters the source to the strided slots, the read is curve-ordered");
        }

        // Topology : a carried `__::topology` (a re-based sub-view / field view) ?:
        // `make_topology` — the value-level twin of `as_topology_t`, paced by the embedding's
        // cosize (the flat SoA per-leaf origins span the cosize, not the shape's count).
        auto bundle = get<__::topology>(bag).value_or(
            kwk::make_topology<element_e, order_t, shapetype>(cosize));
        // Axes : a carried parent's (field view) ?: derived from (kind, shape, order) once here.
        auto space_axes =
            get<__::axes>(bag).value_or(kwk::__::axes_of<element_e, shapetype, order_t> {});

        // The storage slot : the source's selected region, or the empty state.
        auto storage = [ & ]
        {
          if constexpr(function_backed) return __::no_storage {};
          else
          {
            // Gate the per-field pointer source's canonicality before the first field's anchor
            // is taken (an owning table copies instead, so its pointers may live anywhere).
            if constexpr(!owns_region && is_product)
              src.transform(pointer_source_gate_fn<std::remove_cvref_t<decltype(bundle)>> {bundle});

            // Byte size : `region_bytes` over the embedding's cosize — 0 for a carried re-based
            // topology, whose region is never owned.
            auto const byte_size =
                get<__::topology>(bag)
                    .transform(zero_bytes)
                    .value_or(kwk::region_bytes<element_e, order_t, shapetype>(cosize));
            return make_storage<element_e, shapetype, stridetype, order_t>(bag, byte_size);
          }
        }();

        // One `kwk::fill` over the source's own kind, layout-agnostic on the source side : a
        // canonical stride copies sequentially, a free embedding scatters the canonical walk to
        // the strided slots.
        if constexpr(!function_backed && owns_region)
        {
          using src_t = source_slot_t<decltype(src)>;
          if constexpr(!std::is_same_v<src_t, void>)
          {
            gen_opt.transform(single_value_source);
            src.transform(fill_source_fn {
                storage, bundle, space_axes, shp, stride, canon, rebase_offset_of(bag)});
          }
          else if constexpr(collection_table_of<Bag>)
            gen_opt.transform(fill_generator_fn {storage, bundle, space_axes, shp, stride, canon});
        }

        // The finder and callable slots : the bag's options (associative / function-backed
        // spaces), the empty state otherwise.
        auto const finder = get<kwk::finder>(bag).value_or(__::no_finder {});
        auto const gen    = [ & ]
        {
          if constexpr(function_backed) return get<kwk::callable>(bag).value;
          else return __::no_callable {};
        }();
        // The kind slot : the fold's raw kind option.
        auto kind = get<kwk::kind>(bag).value;

        // One assembly, the fixed slot order, the empty state where absent.
        return kwk::collection {
            KWK_FWD(storage),
            kwk::layout {shp, stride},
            KWK_FWD(bundle),
            KWK_FWD(space_axes),
            KWK_FWD(accessor),
            KWK_FWD(finder),
            KWK_FWD(gen),
            KWK_FWD(kind)
        };
      }
    };
  }

  //====================================================================================================================
  /**
    @ingroup container
    @brief The single construction authority for every KIWAKU collection

    Folds an option bag into a concrete `kwk::collection` for every space factory (`kwk::table` /
    `kwk::view` / `kwk::generator`, sub-view builders) : the kind, shape, stride, order, accessor,
    topology and value backend each resolve explicit-setting-first.

    ## Example:
    @include doc/container.cpp
  **/
  //====================================================================================================================
  inline constexpr __::builder_t builder {};
}
