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
    // The element/record type a source option lays out, as a kind : every source option names it
    // as `element_type` — the pointed-to type for a pointer, the container element for a range /
    // array, the unwrapped innermost element for an initializer list (the `source_option` base
    // carries it for the byte-region options), the record for a per-field pointer tuple (the SoA
    // `tuple_option` defines it outright) : the single uniform type face of the source protocol,
    // so the kind folds off one member, no per-source inspection. A collection source is the one
    // exception : its `element_type` is the COLLECTION type (its constness included), so the kind
    // folds off the collection's own `value_type` (the `if constexpr` keeps the dependent nested
    // name out of a template argument list — the GCC 16 type/value-mismatch trap).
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

    // Product (SoA) as-written shape : drop the leading field axis to recover the record space over
    // which each field's fiber extends.
    constexpr auto drop_field_axis = [](auto const& as_written)
    { return kwk::as_shape(kumi::pop_front(as_written.self())); };

    // The function-backed value type is a member of the callable option itself
    // (`__::callable_option<C>::value_type`), deduced once at `kwk::callable = f`. There is no
    // separate value-type chain : the same option rides the bag verbatim and is packed into the
    // collection as its value sink (see `make_view_accessor`).

    // The runtime gate for a borrowed view over a per-field pointer source (a product / SoA
    // source) : the view borrows ONE region anchored at the first field's pointer, and the read
    // path addresses every leaf as base + offset<I>() (the bundle's canonical per-leaf origins),
    // so each field's pointer must be exactly that address — separated allocations are not one
    // region and are refused. Owning tables are exempt : their fill copies each fiber from its
    // own pointer into the fresh region, so the pointers may live anywhere.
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

    // The owning blob an allocator option names : the option's `element_type` is the allocator
    // type, the region is freshly owned at the bag's byte size.
    struct owning_blob_fn
    {
      std::size_t                         byte_size;
      template<typename O> constexpr auto operator()(O const&) const
      {
        using A = std::remove_cvref_t<O>::element_type;
        return kwk::blob<A> {A {}, byte_size};
      }
    };

    // The owning region a space without an allocator takes : a stack region when the geometry is
    // fully static, a heap region otherwise — the heap fallback of the allocator fold. The stack
    // size is the stride's COSIZE over the shape (a free embedding spans the cosize flat elements,
    // not the shape's count) — the same sizing fact the heap `byte_size` carries.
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

    // The borrowed region a source option lends : a `shallow_blob` anchored at the source's
    // pointer. The per-field pointer product anchors at its FIRST field (the fields'
    // canonicality is gated in `make_pack`), the constness of the pointee selects the blob's
    // writability.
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

    // The owning region's heap fallback, lifted lazily over the borrowed region the source
    // lends : the heap allocation happens only when the bag owns no region (a borrowed view
    // never allocates one).
    struct heap_region_fn
    {
      std::size_t    byte_size;
      constexpr auto operator()() const
      {
        return kwk::blob<kwk::heap_allocator> {kwk::heap_allocator {}, byte_size};
      }
    };

    // The storage backend the bag selects : an explicit `kwk::allocator` -> a fresh owning
    // region ; a memory-backed `source` -> a borrowed `shallow_blob` (anchored at the source's
    // first pointer) ; neither -> a fresh owning region (stack when the geometry is fully
    // static, heap otherwise). A function-backed space never reaches here.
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
            // The heap fallback is lazy (`or_else`), not a `value_or` argument : the latter is
            // materialized in all cases — an owning region's allocation when a borrowed view
            // never owns one.
            .or_else(heap_region_fn {byte_size})
            .value;
    }

    // The base carrier a `base_index` option lifts into the pipeline's trailing chain element :
    // a nonzero origin names its `base_t<N>` stage, a 0-based origin contributes nothing (the
    // `n` is a plain local — a dependent nested name may not sit in the template argument list).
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

    // The view : the storage-free, value-blind remapping of a position — a `kwk::pipeline`
    // concatenating the bag's addressing stages : the `kwk::continuous` quantizer (when the bag
    // carries it), the `kwk::boundary` rule verbatim, and the traversal sink, the explicit
    // `kwk::traversal` or the affine dot product by default. The `base_index` origin is a base
    // property of the pipeline, not a stage; an absent stage contributes the empty tuple to
    // `kumi::cat`, so any combination assembles.
    template<typename Bag> static constexpr auto make_view_accessor(Bag const& bag)
    {
      // The addressing origin : the `base_index` setting (0-based by default). A nonzero origin
      // enters the pipeline as its base carrier (the trailing chain element); 0 elides it.
      auto const base =
          get<kwk::base_index>(bag).transform(base_carrier).value_or(kumi::tuple<> {});

      // The terminal sink : the explicit `kwk::traversal` setting when present — a parametric
      // `kwk::morton` / `kwk::hilbert` sink that reads the collection's shape, or `kwk::affine` —
      // else the affine dot product, the default of an indexable collection. The parametric sinks
      // never read the stride; the affine sink is the (pos, stride) inner product.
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

    // A table over a collection : a freshly-owned region with the source's `__::pipeline`
    // carried beside its value source — the one pack route that fills a fresh region from a
    // collection callable (the factory's deduced allocator is the one that owns the region).
    template<typename Bag>
    inline constexpr bool collection_table_of =
        owns_region_of<Bag> && decltype(get<__::pipeline>(std::declval<Bag const&>()))::has_value;

    // The initializer-list source's shape check against the requested shape : a product list's
    // leading axis is its field count, and its inner lists must fit. A product list is
    // (field x record domain) and the inner lists are FLAT : they span the whole record domain,
    // so they must match the requested shape's element COUNT, not its literal form (the fill
    // is layout-agnostic). The `explicit_shp` maybe rides as state : the fit fires where an
    // explicit shape is present — a type-level fact, `Explicit::has_value` — and the source's
    // initializer-list-ness is the other half of the gate.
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

    // The sign fact of an embedding's steps : a step is a count of flat elements, non-negative
    // by definition — a negative one names a slot before the region's origin (an out-of-bounds
    // write at the fill) and a cosize the region formula cannot size. A wildcard step carries
    // no sign : it resolves to 0, and its collision (if any) is the injectivity gate's.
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

    // The embedding's cosize in the SIGNED 64-bit domain : `1 + sum (extent - 1) * step` per
    // flat axis, the leaves widened to a signed 64-bit before the fold (a wildcard extent
    // resolves to 0, exactly as the 32-bit `cosize` and the read paths handle it). This is the
    // same formula the 32-bit layout `cosize` runs, widened so a wide span does not wrap the
    // 32-bit geometry (which would undersize the occupancy buffer and the owning region).
    // A span is valid iff it lands in the layout's size domain, [0, INT_MAX] : a negative span
    // (a stride that runs the region's span below its origin — a non-canonical stride over an
    // empty or under-resolved extent) is not a well-defined function, and a span past INT_MAX
    // leaves the 32-bit geometry, whether it wraps large or small.
    template<typename Shp, typename Stride>
    constexpr std::int64_t embedding_cosize(Shp const& shp, Stride const& stride)
    {
      auto const widen = [](auto v)
      {
        using V = std::remove_cvref_t<decltype(v)>;
        if constexpr(kwk::is_wildcard_v<V>) return std::int64_t {0};
        else return static_cast<std::int64_t>(v);
      };
      // One term, clamped : the negative-step gate above admits only `s >= 0`, and extents are
      // non-negative counts (`em1 >= -1`), so the product leaves the signed 64-bit domain only
      // when `em1 > 0` and `s > INT64_MAX / em1` — a wide step. The empty-axis case
      // (`em1 == -1`) is exactly `-s`, in domain for the admitted `s` (and the overflow test
      // would divide `INT64_MIN / -1`, which is undefined).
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

    // Whether an embedding's cosize lands in the layout's size domain : the 32-bit `size_type`
    // the region and the reads run on. A span below 0 is not a well-defined function (the
    // region's span runs before its origin), a span past INT_MAX would wrap the 32-bit geometry.
    constexpr bool embedding_cosize_in_domain(std::int64_t cosize)
    {
      return cosize >= 0 && cosize <= static_cast<std::int64_t>(
                                          std::numeric_limits<kwk::config::size_type>::max());
    }

    // The readout fit of the resolved stride (an explicit `of_stride` ?: the derived canonical
    // one) over a source that names an element extent — one check for both routes, in
    // `derive_layout` :
    //   + a BORROWED view's reads resolve positions straight into the source's bytes, so the
    //     embedding's cosize over the merged shape must not run past the extent it borrows ;
    //   + an OWNING table sizes its region by that cosize, so a gapped cosize is fine — its
    //     fill reads the source's elements, one per shape position, so the extent only has to
    //     carry the shape's element count.
    // The extent is the range's runtime `size()` or the array's static `size` — the one face
    // each names (the requires clauses keep the other unformed) ; a source naming neither (a
    // raw pointer, a per-field pointer product, an initializer list) is the ndim gate's alone.
    template<bool OwnsRegion, typename Shp, typename Stride> struct stride_fit_fn
    {
      Shp                                 shp;
      Stride                              stride;

      template<typename S> constexpr auto operator()(S const& s) const
      {
        using src_t           = std::remove_cvref_t<decltype(s)>;
        // The resolved stride's requirement over the extent : the owning table sizes its region
        // by the cosize, so the extent only has to carry the shape's element count ; the borrowed
        // view reads straight into the source's bytes, so the cosize itself must fit.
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

    // The one-value-source gate : an owning table holds ONE value source — a byte region and a
    // packed callable are two, and the double-spelled bag is a contradiction, not a precedence.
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

    // The borrowed product view's pointer gate : the per-field pointers must be one canonical
    // region anchored at the first field (an owning table's fill copies each fiber, so its
    // pointers may live anywhere — the gate is the view's alone).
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

    // The zero byte size of a re-based space : it carries its parent's re-based topology, so its
    // region is never owned.
    struct zero_bytes_fn
    {
      template<typename T> constexpr auto operator()(T const&) const { return std::size_t {0}; }
    } inline constexpr zero_bytes;

    // The fresh-region fill over a memory-backed source : the source's own kind selects the
    // `kwk::fill`, the rebase offset anchors the readout, and the space's stride drives the
    // placement (a gapped free embedding scatters each source element to its strided slot,
    // read in the source's canonical walk).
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

    // The fresh-region fill of a table over a function-backed collection : the flat fill of the
    // source's packed generator at offset 0, paced by the space's stride (the slot `f` holds
    // `gen(f)` — the generator is a function of the flat slot, not of the walk position).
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
      // The single construction contract : one option bag -> one collection, in three phases —
      // take the source's resolved properties, gate the user's options against them, assemble.
      // Every source route shares the fold (`derive_layout`) and the assembly (`make_pack`) ;
      // they differ only in how the source's properties are taken.
      //
      // A bag whose `source` slot holds a COLLECTION is the special case : the collection
      // already carries its resolved options, so the route takes them directly off the
      // collection's public interface — `collection_bag` re-expresses its kind, recovered
      // storage order, shape and pipeline as a plain option bag, the value source re-pointed
      // at the built region. The user's bag is gated against the collection
      // (`check_collection_source`), then merged over that taken bag (`right_merge`, the user
      // wins), the source field consumed, and the merged bag folded by the shared assembly.
      // The route is read off the bag's `source` slot alone (`bag_holds_collection`), so the
      // deduced return type sees a single `make_pack` : a fall-through `make_pack(bag)` would
      // treat the collection as a raw byte region, its accessor and order re-derived from the
      // user bag's defaults.
      //
      // The signature constraint refuses a PARAMETRIC rebase (a collection source plus an
      // `offset`) : the curve over the sub-region is not the source's curve restricted to the
      // slice. The user-facing routes reject it at their own signatures (a soft SFINAE
      // diagnostic at the call site) ; the constraint backstops the direct `kwk::builder` call,
      // the one route no other gate sees. A constraint — not a body `static_assert` — so the
      // refusal is SFINAE-soft and testable with `TTS_EXPECT_NOT_COMPILES`.
      template<typename Bag>
        requires(!parametric_rebase<Bag>)
      static constexpr auto operator()(Bag const& bag)
      {
        if constexpr(bag_holds_collection<Bag>)
        {
          // `collection()` returns `C&` (the held collection's own constness). Bind a plain
          // lvalue reference — a `const&` would add constness and re-point a read-only borrow.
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

      // The layout phase : fold the bag into the four layout slots it does not carry yet —
      // kind, shape, storage order, stride — and return the bag with those slots filled. Every
      // slot is a monadic fold over the bag itself : the explicit user setting first, then the
      // slot's own fallback (the source / callable / default chain for kind and shape, the
      // derived stride, the row-major default for order). The pipeline, the topology and the
      // axes stay exactly as the bag carries them (the pack derives them when absent).
      template<typename Bag> static constexpr auto derive_layout(Bag const& bag)
      {
        // The element kind : an explicit `kwk::as<K>`, else the source's `element_type` (a
        // collection source's folds to its own `value_type`), else the callable's return
        // type, else `kwk::real64` — a kind at every level, so no absence survives the fold.
        // The pack carries the raw kind option.
        auto src      = get<kwk::source>(bag);
        auto gen_opt  = get<kwk::callable>(bag);
        auto src_kind = src.transform(source_kind);
        // The value type a callable (function-backed) option produces, as a kind : its `value_type`
        // member, deduced once at `kwk::callable = f`.
        auto gen_kind = gen_opt.transform(
            [ & ](auto const& g)
            { return kwk::as<typename std::remove_cvref_t<decltype(g)>::value_type>(); });
        auto kind = get<kwk::kind>(bag).value_or(src_kind.value_or(gen_kind.value_or(kwk::real64)));

        using element_e             = typename decltype(kind)::element_type;
        constexpr bool is_product   = kumi::concepts::product_type<element_e>;

        // Shape : explicit `of_shape` ?: source shape ?: callable shape ?: the unknown
        // single-element shape. A product initializer-list source lays its leading axis over
        // the fields, so its record shape drops that field axis (a collection source never
        // reaches the source-shape fallback : its derived bag always carries `of_shape`).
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
        // The callable's `shape_of` lives in `kwk::__` (not in the option's ADL set), so it is
        // qualified explicitly.
        auto gen_shape = gen_opt.transform([](auto const& g) { return kwk::__::shape_of(g); });

        auto shp =
            explicit_shp.value_or(src_shape.value_or(gen_shape.value_or(kwk::shape {kwk::_})));

        // An initializer-list source's shape is authoritative : a product list's leading axis
        // is its field count, and its inner lists must match the requested shape (the fit
        // fires where an explicit shape is present — the `explicit_shp` maybe rides the
        // functor's state).
        src.transform(il_shape_check_fn<element_e, decltype(explicit_shp)> {explicit_shp});

        // The storage order : the explicit `kwk::storage_order`, else the row-major default.
        // The order is a construction-time value alone : it fixes the axes' arrangement and
        // the bundle's byte geometry, both folded into the CARRIED axes and bundle — the
        // collection never stores the order itself (a collection-source view recovers it from
        // the source's stored axes).
        auto order = get<kwk::storage_order>(bag).value_or(kwk::row_major_order);
        auto stride =
            get<kwk::of_stride>(bag).or_else([ & ] { return kwk::to_stride(shp, order); }).value;

        // An explicit `kwk::of_stride` is a free embedding of the shape's positions into the flat
        // index : it need not be the canonical one, but its dimensionality is a type-level fact —
        // one step per FLAT shape dimension. The check runs on the flat counts, not the top-level
        // arities : a nested (blocked) layout legitimately pairs a sole-extent wrapped shape with
        // a flat stride (the sub-view's group remainder), and the read resolves over the flat
        // axes. A hard error : a `static_assert` in the builder body fires even in the factory's
        // SFINAE context, and the allowlist keeps `of_stride` otherwise free.
        using shp_t      = std::remove_cvref_t<decltype(shp)>;
        using stridetype = std::remove_cvref_t<decltype(stride)>;
        static_assert(kumi::size_v<kumi::result::flatten_all_t<shp_t>> ==
                          kumi::size_v<kumi::result::flatten_all_t<stridetype>>,
                      "[KWK] - an explicit of_stride must carry one step per shape dimension");

        constexpr bool explicit_of_stride =
            decltype(get<kwk::of_stride>(std::declval<Bag const&>()))::has_value;
        if constexpr(explicit_of_stride)
        {
          // A free embedding's steps are non-negative counts of flat elements : a negative step
          // names a slot before the region's origin (an out-of-bounds write at the fill) and a
          // cosize the region formula cannot size. A hard error, in the builder body, as the
          // dimensionality gate above — a fully static stride is a type-level fact (a
          // static_assert, which fires even in the factory's SFINAE context), a dynamic step a
          // runtime value (a KWK_ERROR). A derived canonical stride is exempt by construction (a
          // product of extents) : the check is the explicit of_stride's alone.
          if constexpr(kwk::concepts::fully_static<stridetype>)
            static_assert(!has_negative_step(stridetype {}),
                          "[KWK] - an explicit of_stride step is a count of flat elements, not "
                          "a negative offset");
          else if(has_negative_step(stride))
            KWK_ERROR("[KWK] - an explicit of_stride step is a count of flat elements, not "
                      "a negative offset");

          // The embedding's cosize, in the signed 64-bit domain : the 32-bit layout `cosize`
          // this span runs on wraps below 0 and above INT_MAX, so a wide free embedding
          // undersizes the occupancy buffer and the owning region (whether it wraps large or
          // small), and a negative span (a non-canonical stride over an empty or
          // under-resolved extent) is not a well-defined function. The span must land in the
          // layout's size domain, [0, INT_MAX]. A fully static span is a type-level fact - a
          // static_assert, which fires even in the factory's SFINAE context (and, for a fully
          // static geometry, before the owning region's compile-time stack blob is ever
          // sized) ; a dynamic span a runtime value.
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

          // A free embedding is injective : no two positions share a slot. A colliding stride
          // makes the fill's last write silently win (a view's read at the shared slot is
          // ambiguous) — a zero or repeated step, and a wildcard step (which resolves to 0),
          // collide wherever the axis has extent above one. The canonical stride is a bijection
          // by construction, so only a non-canonical embedding pays the occupancy walk : the
          // shape's positions dotted with the stride must land in distinct slots of [0, cosize).
          auto const canon = kwk::to_stride(shp, order);
          if(stride != canon)
          {
            // `wide` is in the size domain, [0, INT_MAX], by the gate above — the cast to the
            // allocator's unsigned byte count cannot truncate.
            std::size_t const bytes = static_cast<std::size_t>(wide);
            char* const       seen  = static_cast<char*>(std::malloc(bytes));
            if(!seen)
              KWK_ERROR("[KWK] - the embedding's occupancy check could not allocate its buffer");
            std::memset(seen, 0, bytes);
            bool collision = false;
            // The walk is `noexcept` (the shared `for_each`) : the lambda flags a collision, the
            // check — and its throw — run outside it. Every slot lands in [0, cosize) : the steps
            // are non-negative (the gate above) and the cosize spans the max position's dot.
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

        // The four folded slots as the layout's own bag, merged over the input : a folded slot
        // never loses to the user's, and every other slot rides the bag through unchanged.
        auto layout = kwk::options {kwk::kind          = kind,
                                    kwk::of_shape      = shp,
                                    kwk::of_stride     = stride,
                                    kwk::storage_order = order};
        return right_merge(bag, layout);
      }

      // The component pack : the single assembly of every space. The pack has a fixed shape —
      // (storage, layout, bundle, axes, accessor, finder, callable, kind) — and the assembly
      // substitutes the empty slot marker for a component the space does not carry, so every
      // space is one unconditional `kwk::collection{...}`. The layout facts read off the
      // (already-folded) bag's slots. The three carry-or-derive components resolve the same
      // way : a carried slot (a sub-view / field view carries its parent's re-based pipeline,
      // topology and axes verbatim) ?: derived — the accessor from the bag's addressing stages
      // (`make_view_accessor`), the bundle and the axes from the folded (kind, shape, order).
      // The finder and the callable are orthogonal slots : a memory-backed space packs the
      // region `make_storage` selects and reads its values from it ; a function-backed one
      // packs the bag's callable as its value sink and owns no storage at all (a packed blob
      // would be dead weight, possibly an allocation nothing reads) ; an associative space
      // packs the bag's finder beside whichever value backend it carries. A space naming both
      // a finder and a callable is associative AND function-backed : the key resolves through
      // the finder to a flat index and the callable computes the value at that index (the read
      // composes the two slots).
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
        // A function-backed space : the bag's callable IS the value sink, except a table over
        // a function-backed collection source (`collection_table_of`), whose fresh region is
        // the flat fill of the source's callable : its pack is memory-backed.
        constexpr bool function_backed =
            decltype(get<kwk::callable>(std::declval<Bag const&>()))::has_value &&
            !collection_table_of<Bag>;

        auto const src     = get<kwk::source>(bag);
        auto const gen_opt = get<kwk::callable>(bag);
        auto       shp     = get<kwk::of_shape>(bag).value;
        auto       stride  = get<kwk::of_stride>(bag).value;
        // The embedding's flat extent : the stride's cosize over the shape — the span the
        // topology and the byte size pace (a gapped free embedding spans more flat elements
        // than the shape's position count, and the read resolves positions straight into that
        // span). The source's element walk : the shape's canonical stride for the space's
        // order — the index a gapped embedding reads each position's source element at (a
        // compact stride addresses the source sequentially, in its own slot order).
        auto const cosize  = static_cast<kwk::config::position_type>(stride.cosize(shp));
        auto const order   = get<kwk::storage_order>(bag).value;
        auto const canon   = kwk::to_stride(shp, order);

        // The view : a carried `__::pipeline` ?: the bag's addressing stages.
        auto       accessor =
            get<__::pipeline>(bag).or_else([ & ] { return make_view_accessor(bag); }).value;

        // A parametric read takes the curve's flat index straight as the region slot, so the
        // fresh region must be populated in that same flat order. Two fill shapes break it : a
        // PRODUCT fill writes each leaf through the bundle's (standard) per-leaf address, and a
        // NON-canonical embedding scatters the source's canonical walk to the strided slots —
        // neither is the flat copy the curve-ordered read assumes. The canonical compact
        // uniform table is the one populated parametric table : its flat copy IS the flat copy
        // the curve reads. A direct callable table owns no region, so it is never populated.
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

        // ONE construction path for every kind : `make_topology` is the value-level twin of
        // `as_topology_t` — a product kind yields the `make_bundle` bundle, a uniform one the
        // single bare fiber. A sub-view / field view carries the parent's re-based topology
        // verbatim : the dispatch is then skipped. The region is paced by the embedding's cosize
        // (the flat SoA per-leaf origins span the cosize, not the shape's count).
        auto bundle = get<__::topology>(bag).value_or(
            kwk::make_topology<element_e, order_t, shapetype>(cosize));
        // The axes are a property of the space, stored in the component pack — never rebuilt at
        // the read site : a field view (or a sub-view of one) keeps the parent's axes carried
        // in the bag, every other space derives them from its (kind, shape, order) once, here.
        auto space_axes =
            get<__::axes>(bag).value_or(kwk::__::axes_of<element_e, shapetype, order_t> {});

        // The storage slot : the region the bag's source selects, or the empty state (a
        // function-backed space owns no addressable region).
        auto storage = [ & ]
        {
          if constexpr(function_backed) return __::no_storage {};
          else
          {
            // A borrowed view over a per-field pointer source anchors its single region at the
            // first field's pointer — gate the remaining fields' canonicality before the
            // anchor is taken (an owning table copies instead, so its pointers may live
            // anywhere).
            if constexpr(!owns_region && is_product)
              src.transform(pointer_source_gate_fn<std::remove_cvref_t<decltype(bundle)>> {bundle});

            // The byte size : the space's `region_bytes` fact over the embedding's cosize (a free
            // stride spans the cosize flat elements, not the shape's count), 0 when the bag
            // carries a re-based topology (a borrowed sub-view / field view, whose region is
            // never owned).
            auto const byte_size =
                get<__::topology>(bag)
                    .transform(zero_bytes)
                    .value_or(kwk::region_bytes<element_e, order_t, shapetype>(cosize));
            return make_storage<element_e, shapetype, stridetype, order_t>(bag, byte_size);
          }
        }();

        // The fresh-region fill : the single `kwk::fill` algorithm over the source's own kind —
        // an initializer list, a product memory source, a uniform region, a product collection
        // (the flat double readout at the rebase offset), or a function-backed source's packed
        // generator (the one case where the bag's `source` slot is absent : a function-backed
        // collection carries its value in the `callable` slot, and the table's fresh region is
        // the fill of that generator). Every fill is layout-agnostic on the source side and
        // accessor-independent : the table carries the source's pipeline and reads through it.
        // The placement honors the space's free embedding : a canonical stride copies the
        // source sequentially (element `k` in slot `k`), a non-canonical one iterates the
        // shape's positions and scatters each — read in the source's canonical walk — to its
        // strided slot, so every position a read resolves holds source data and the source
        // needs no more than the shape's element count.
        if constexpr(!function_backed && owns_region)
        {
          using src_t = source_slot_t<decltype(src)>;
          if constexpr(!std::is_same_v<src_t, void>)
          {
            // An owning table holds ONE value source : a byte region and a packed
            // callable are two — the double-spelled bag is a contradiction, not a
            // precedence.
            gen_opt.transform(single_value_source);
            src.transform(fill_source_fn {
                storage, bundle, space_axes, shp, stride, canon, rebase_offset_of(bag)});
          }
          else if constexpr(collection_table_of<Bag>)
            gen_opt.transform(fill_generator_fn {storage, bundle, space_axes, shp, stride, canon});
        }

        // The finder slot : the bag's finder (an associative space), or the empty state.
        auto const finder = get<kwk::finder>(bag).value_or(__::no_finder {});
        // The callable slot : the bag's callable (a function-backed space), or the empty state
        // (a memory-backed space reads its values from the packed region).
        auto const gen    = [ & ]
        {
          if constexpr(function_backed) return get<kwk::callable>(bag).value;
          else return __::no_callable {};
        }();
        // The kind slot : the fold's raw kind option (the user's explicit `kwk::as<K>` when
        // named), moved into the pack.
        auto kind = get<kwk::kind>(bag).value;

        // One assembly for every space : the fixed slot order, the empty state where absent
        // (moving the storage and the layout members).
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

    Folds an option bag into a concrete `kwk::collection` : the element kind (explicit
    `kwk::as<K>`, else the source's pointee, else the callable's return type, else
    `kwk::real64`), the shape (explicit `kwk::of_shape`, else the source's, else the callable's,
    else the unknown single-element shape), the stride (explicit `kwk::of_stride`, else the
    canonical `kwk::storage_order`-derived one), the accessor pipeline, the topology bundle and
    the value backend — a `kwk::callable` packs the function-backed value sink with no storage at
    all; otherwise the storage (borrowed, or a freshly owned region when a `kwk::table` /
    `kwk::allocator` deduced one).

    The three space factories — `kwk::table` (allocation), `kwk::view` (non-owning) and
    `kwk::generator` (function-backed) — plus every sub-view builder, all route through it, so a
    collection's component pack is assembled in exactly one place.

    ## Example:
    @include doc/container.cpp
  **/
  //====================================================================================================================
  inline constexpr __::builder_t builder {};
}
