//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/memory/blob.hpp>
#include <kiwaku/utility/layout.hpp>
#include <kiwaku/utility/layout/axes.hpp>
#include <kiwaku/utility/accessor.hpp>
#include <kiwaku/utility/topology.hpp>
#include <kiwaku/detail/product_type.hpp>
#include <kiwaku/detail/type_traits.hpp>
#include <kiwaku/fwd.hpp>
#include <kiwaku/container/collection.hpp>
#include <kiwaku/settings/options.hpp>
#include <kiwaku/settings/kind.hpp>
#include <kiwaku/settings/source.hpp>
#include <kiwaku/settings/source/collection_source.hpp>
#include <kiwaku/settings/allocator.hpp>
#include <kiwaku/settings/layout.hpp>
#include <kiwaku/settings/accessor.hpp>
#include <kiwaku/settings/base_index.hpp>

#include <cstring>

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

    // Select the concrete storage backend from what the option bag carries: an allocator /
    // `deduce_allocator` -> a fresh owning region; a memory-backed `source` -> shallow_blob
    // (borrowed); neither -> a fresh owning heap region. A function-backed space never reaches
    // here : the assembly packs the bag's `callable` option as the value sink and owns no storage
    // at all.
    template<typename E,
             kwk::concepts::shape  Shp,
             kwk::concepts::stride Stride,
             typename Order,
             typename Bag>
    static constexpr auto make_storage(Bag const& bag, std::size_t byte_size)
    {
      auto const     src         = get<kwk::source>(bag);
      constexpr bool owns_region = owns_region_of<Bag>;

      if constexpr(owns_region)
      {
        if constexpr(decltype(get<kwk::allocator>(bag))::has_value)
        {
          using A = typename decltype(get<kwk::allocator>(bag))::element_type;
          return kwk::blob<A> {A {}, byte_size};
        }
        else if constexpr(kwk::concepts::fully_static<Stride> && kwk::concepts::fully_static<Shp>)
        {
          using A =
              kwk::stack_allocator<kwk::region_bytes<E, Order, Shp>(
                                       static_cast<kwk::config::position_type>(Shp {}.size())),
                                   get_alignment<E>>;
          return kwk::blob<A> {};
        }
        else
        {
          return kwk::blob<kwk::heap_allocator> {kwk::heap_allocator {}, byte_size};
        }
      }
      else if constexpr(decltype(src)::has_value)
      {
        auto pointers = source_pointer(src.value);
        if constexpr(kumi::concepts::product_type<std::remove_cvref_t<decltype(pointers)>>)
        {
          // A per-field pointer source (a product / SoA source) : the single borrowed region is
          // anchored at the FIRST field's pointer — the remaining fields are addressed from it
          // through the bundle's per-leaf byte offsets (their canonicality is checked in `build`
          // before this point : a borrowed view has one region, so the fields must be its
          // canonical layout).
          auto* const    p0       = kumi::get<0>(pointers);
          constexpr bool borrowed = std::is_const_v<std::remove_pointer_t<decltype(p0)>>;
          if constexpr(borrowed)
            return kwk::blob<kwk::shallow_blob<false>> {reinterpret_cast<std::byte const*>(p0)};
          else return kwk::blob<kwk::shallow_blob<true>> {reinterpret_cast<std::byte*>(p0)};
        }
        else
        {
          auto* const    p        = pointers;
          constexpr bool borrowed = std::is_const_v<std::remove_pointer_t<decltype(p)>>;
          if constexpr(borrowed)
            return kwk::blob<kwk::shallow_blob<false>> {reinterpret_cast<std::byte const*>(p)};
          else return kwk::blob<kwk::shallow_blob<true>> {reinterpret_cast<std::byte*>(p)};
        }
      }
      else
      {
        return kwk::blob<kwk::heap_allocator> {kwk::heap_allocator {}, byte_size};
      }
    }

    // The view : the storage-free, value-blind remapping of a position. The assembled chain is a
    // `kwk::pipeline` built by concatenating the bag's addressing stages : the `kwk::continuous`
    // front gate (the quantizer, when the bag carries it), the leading origin shift
    // `kwk::shifted_base<N>` folded from the `base_index` origin (elided for N == 0), the boundary
    // rule carried verbatim (the option built once by `kwk::boundary = kwk::clamp`, a single
    // construction authority), and the traversal sink — the explicit `kwk::traversal` setting (a
    // parametric `kwk::morton` / `kwk::hilbert`, or `kwk::affine`), defaulting to the affine dot
    // product. The order reproduces the former view exactly : base shift -> boundary -> traversal
    // (the sink). An absent stage contributes the empty tuple, so `kumi::cat` assembles any
    // combination.
    template<typename Bag> static constexpr auto make_view_accessor(Bag const& bag)
    {
      // The addressing origin : the `base_index` setting — `kwk::fortran_index` maps a 1-based
      // logical coordinate onto physical n - 1, `kwk::c_index` is the 0-based default. A nonzero
      // origin enters the chain as the leading `kwk::shifted_base<N>` adapter; 0 elides it.
      auto                         base_index_opt = get<kwk::base_index>(bag);
      static constexpr std::size_t origin         = []<typename M>(M const& m)
      {
        if constexpr(M::has_value)
        {
          using opt_t = std::remove_cvref_t<decltype(m.value)>;
          return static_cast<std::size_t>(opt_t {});
        }
        else return std::size_t {0};
      }(base_index_opt);

      auto const shift = []<std::size_t N>()
      {
        if constexpr(N != 0) return kumi::tuple {kwk::__::shifted_base_t<N> {}};
        else return kumi::tuple<> {};
      }.template operator()<origin>();

      // The terminal sink : the explicit `kwk::traversal` setting when present — a parametric
      // `kwk::morton` / `kwk::hilbert` sink that reads the collection's shape, or `kwk::affine` —
      // else the affine dot product, the default of an indexable collection. The parametric sinks
      // never read the stride; the affine sink is the (pos, stride) inner product.
      auto const sink  = get<kwk::traversal>(bag).value_or(kwk::affine);

      auto const chain = kumi::cat(get<kwk::continuous>(bag).as_tuple(),
                                   shift,
                                   get<kwk::boundary>(bag).as_tuple(),
                                   kumi::tuple {sink});
      return kumi::apply(
          [](auto&&... s)
          { return kwk::pipeline<std::remove_cvref_t<decltype(s)>...>(KWK_FWD(s)...); },
          chain);
    }

    // The initializer-list source : the one source the fill takes by shape (a borrowed
    // `kwk::view` over an initializer list is rejected by construction, and the list names no
    // layout — the inner sub-lists are flat).
    template<typename E, typename Storage, typename Bundle, typename Axes, concepts::shape Shp>
    static constexpr void fill_initializer_list(Storage&    storage,
                                                Bundle&     bundle,
                                                Axes const& ax,
                                                Shp const&  shp,
                                                auto const& src)
    {
      if constexpr(kumi::concepts::product_type<E>)
      {
        // Each inner sub-list fills its own leaf's fiber through the bundle's per-leaf address,
        // so every layout (flat SoA, interleaved AoS, nested) fills the same way.
        [ & ]<std::size_t... I>(std::index_sequence<I...>)
        {
          (src.template fill_field<I>(storage.data(), bundle, ax, shp), ...);
        }(std::make_index_sequence<kumi::size_v<E>> {});
      }
      else src.fill_uniform(reinterpret_cast<E*>(storage.data()));
    }

    // The product memory source : a per-field pointer product (separated allocations) or a
    // single pointer to records (AoS). Neither is a borrowable kiwaku layout — a record pointer
    // names the C++ aggregate, and no storage order reproduces it for a nested kind over a nested
    // shape — so the fill is direct : every leaf is read from the source and written through the
    // bundle's per-leaf address over the space's axes, the destination layout (flat SoA,
    // interleaved AoS, blocked) irrelevant to the write. The kind is read off the bundle (the
    // caller threads no kind argument).
    template<typename Storage, typename Bundle, typename Axes, concepts::shape Shp, typename Sp>
    static constexpr void fill_product_memory(Storage&    storage,
                                              Bundle&     bundle,
                                              Axes const& ax,
                                              Shp const&  shp,
                                              Sp const&   sp,
                                              std::size_t count)
    {
      using E               = typename Bundle::kind_type;
      std::byte* const base = storage.data();
      if constexpr(kumi::concepts::product_type<std::remove_cvref_t<Sp>>)
      {
        // A fiber-bundle source : one pointer per flattened leaf.
        auto const lsrc = kumi::flatten_all(sp);
        for(kwk::config::position_type k = 0; k < count; ++k)
          [ & ]<std::size_t... I>(std::index_sequence<I...>)
          {
            ((bundle.template get<I>(base, k, ax, shp) = kumi::get<I>(lsrc)[ k ]), ...);
          }(std::make_index_sequence<kwk::__::leaf_count_v<E>> {});
      }
      else
      {
        // An array-of-structures source : the record is read as its C++ aggregate and transposed
        // across every flattened leaf.
        using record_t          = std::remove_pointer_t<std::remove_cvref_t<Sp>>;
        auto const* src_records = reinterpret_cast<record_t const*>(sp);
        for(kwk::config::position_type k = 0; k < count; ++k)
        {
          auto const leaves = kwk::__::leafs_of<E>(src_records[ k ]);
          [ & ]<std::size_t... I>(std::index_sequence<I...>)
          {
            ((bundle.template get<I>(base, k, ax, shp) = kumi::get<I>(leaves)), ...);
          }(std::make_index_sequence<kwk::__::leaf_count_v<E>> {});
        }
      }
    }

    // A product table over a collection source : the flat double readout — each leaf is read
    // from the source's own topology (its per-leaf origin, its axes and shape) at the flat index
    // anchored at the rebase offset, and written through the destination bundle's per-leaf
    // address. Layout-agnostic on both sides (the source's tiling and the table's are each
    // addressed by their own bundle), accessor-independent (the pipeline applies at the read, on
    // both sides, over an already-correct region), and correct for any (re-)tiling — the one
    // fill a blocked source needs. The kind is read off the bundle (the caller threads no kind
    // argument).
    template<typename Storage, typename Bundle, typename Axes, concepts::shape Shp, typename Src>
    static constexpr void fill_collection_product(Storage&                   storage,
                                                  Bundle&                    bundle,
                                                  Axes const&                ax,
                                                  Shp const&                 shp,
                                                  Src const&                 src,
                                                  kwk::config::position_type offset,
                                                  kwk::config::position_type count)
    {
      using E            = typename Bundle::kind_type;
      auto const& s_topo = src.collection()->topology();
      auto const& s_ax   = src.collection()->axes();
      auto const& s_shp  = src.collection()->shape();
      auto* const s_base = source_pointer(src);
      [ & ]<std::size_t... L>(std::index_sequence<L...>)
      {
        for(kwk::config::position_type k = 0; k < count; ++k)
          ((bundle.template get<L>(storage.data(), k, ax, shp) =
                s_topo.template get<L>(s_base, offset + k, s_ax, s_shp)),
           ...);
      }(std::make_index_sequence<kwk::__::leaf_count_v<E>> {});
    }

    // A table over a function-backed source : the callable is read at each flat index (its own
    // offset already re-based into the packed callable) and written through the bundle's
    // per-leaf address — accessor-independent for every pipeline, because the table carries the
    // source's pipeline and reads through it, so slot `f` holds `gen(f)` and a read at a
    // position `p` resolves `pipeline(p)` into the very slot the source's view would call. A
    // uniform kind writes straight through the bare fiber.
    template<typename E,
             typename Storage,
             typename Bundle,
             typename Axes,
             concepts::shape Shp,
             typename Gen>
    static constexpr void fill_callable(Storage&                   storage,
                                        Bundle&                    bundle,
                                        Axes const&                ax,
                                        Shp const&                 shp,
                                        Gen const&                 gen,
                                        kwk::config::position_type count)
    {
      if constexpr(kumi::concepts::product_type<E>)
      {
        [ & ]<std::size_t... L>(std::index_sequence<L...>)
        {
          for(kwk::config::position_type k = 0; k < count; ++k)
          {
            auto const vals = kwk::__::leafs_of<E>(gen(k));
            ((bundle.template get<L>(storage.data(), k, ax, shp) = kumi::get<L>(vals)), ...);
          }
        }(std::make_index_sequence<kwk::__::leaf_count_v<E>> {});
      }
      else
      {
        for(kwk::config::position_type k = 0; k < count; ++k)
          bundle(storage.data(), k, ax, shp) = gen(k);
      }
    }

    // A table over a collection : a freshly-owned region with the source's `__::pipeline`
    // carried beside its value source — the one pack route that fills a fresh region from a
    // collection callable (the factory's deduced allocator is the one that owns the region).
    template<typename Bag>
    inline constexpr bool collection_table_of =
        owns_region_of<Bag> && decltype(get<__::pipeline>(std::declval<Bag const&>()))::has_value;

    struct builder_t
    {
      // The single construction contract : one option bag -> one collection. A bag whose
      // `source` slot holds a COLLECTION is the collection-source route : the collection's
      // components are re-derived as a bag (`collection_bag`, the value source re-pointed),
      // gated against the user's bag, and the merge of the two is built — the user's settings
      // win on conflict, the source field consumed (re-pointed by `collection_bag`). The route
      // is read off the bag's `source` slot alone (`bag_holds_collection`), so the deduced
      // return type sees a single `build` : a fall-through `build(bag)` would treat the
      // collection as a raw byte region and deduce a different element type.
      template<typename Bag> static constexpr auto operator()(Bag const& bag)
      {
        if constexpr(bag_holds_collection<Bag>)
        {
          // `collection()` returns `C&` (the held collection's own constness). Bind a plain
          // lvalue reference — a `const&` would add constness and re-point a read-only borrow.
          auto& col = get<kwk::source>(bag).value.collection();
          check_collection_source(col, bag);
          return build(right_merge(collection_bag(col, bag), strip_fields<source_id>(bag)));
        }
        else
        {
          return build(bag);
        }
      }

      // The layout a bag folds into : the (kind, shape, order, stride, element count,
      // accessor, topology, axes) the two packs share — the inference phase of `build`, with
      // the element kind and the (shape, stride, order, accessor) types it fixes.
      template<typename Kind,
               typename Shp,
               typename Stride,
               typename Order,
               typename Accessor,
               typename Bundle,
               typename Axes>
      struct build_layout
      {
        Kind                       kind;
        Shp                        shp;
        Stride                     stride;
        Accessor                   accessor;
        Bundle                     bundle;
        Axes                       space_axes;
        kwk::config::position_type count;
        std::size_t                byte_size;

        using element_e                  = typename Kind::element_type;
        using shapetype                  = Shp;
        using stridetype                 = Stride;
        using order_t                    = Order;
        using accessor_t                 = Accessor;
        static constexpr bool is_product = kumi::concepts::product_type<element_e>;
      };

      // The layout phase : fold the bag into the (kind, shape, order, stride, element count,
      // accessor, topology, axes) the two packs share. Every other fact the packs read is
      // derived from the bag itself (the value source, the callable, the finder).
      template<typename Bag> static constexpr auto derive_layout(Bag const& bag)
      {
        // The element kind folds monadically : an explicit `kwk::as<K>`, else the source's own
        // `element_type` (the uniform source protocol — a collection source's is the collection
        // type, folded to its own `value_type`), else the callable's return type, else
        // `kwk::real64` — a kind at every level, so no absence survives the fold. The pack
        // carries the raw kind option (the collection reads `kind_t` off it).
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
        // single-element shape. A product initializer-list source lays its leading axis over the
        // fields, so its record shape drops that field axis. A collection source never reaches
        // the source-shape fallback (its derived bag always carries `of_shape`).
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

        // An initializer-list source's shape is authoritative : an explicit `of_shape` must agree
        // (literally for a uniform list; on the inner record shape for a product list).
        if constexpr(decltype(src)::has_value && decltype(explicit_shp)::has_value)
        {
          using src_t = std::remove_cvref_t<decltype(src.value)>;
          if constexpr(is_initializer_list_source_v<src_t>)
          {
            auto as_written = shape_of(src.value);
            if constexpr(is_product)
            {
              // A product list is (field x record domain) and the inner lists are FLAT : they
              // span the whole record domain, so they must match the requested shape's element
              // COUNT, not its literal form — the fill is layout-agnostic (the flat index domain
              // is routed through the axes' byte formula under whatever shape the table carries).
              if(drop_field_axis(as_written).size() != explicit_shp.value.size() ||
                 kumi::get<0>(as_written.self()) != kumi::size_v<element_e>)
                KWK_ERROR("[KWK] - initializer-list source must match the requested shape");
            }
            else if(as_written != explicit_shp.value)
              KWK_ERROR("[KWK] - initializer-list source must match the requested shape");
          }
        }

        // A product initializer-list source's leading (field) axis must equal the product kind's
        // field count.
        if constexpr(decltype(src)::has_value)
        {
          using src_t = std::remove_cvref_t<decltype(src.value)>;
          if constexpr(is_initializer_list_source_v<src_t> && is_product)
            if(kumi::get<0>(shape_of(src.value).self()) != kumi::size_v<element_e>)
              KWK_ERROR("[KWK] - initializer-list source field count must match the product kind");
        }

        auto order = get<kwk::storage_order>(bag).value_or(kwk::row_major_order);
        auto stride =
            get<kwk::of_stride>(bag).or_else([ & ] { return kwk::to_stride(shp, order); }).value;

        // The view is delegated to `make_view_accessor`; the freshly-owned region, when a source
        // populates it, to the fills below (the initializer-list / product-memory / uniform-byte
        // / collection double-readout fills, the callable flat fill). What is left here is the
        // layout + topology selection over the (already-folded) element type, shape and stride.
        using shapetype  = std::remove_cvref_t<decltype(shp)>;
        using stridetype = std::remove_cvref_t<decltype(stride)>;

        // The product kind's storage is a transpose of its [leaf x element] array, chosen by the
        // storage order : row-major keeps the SoA default, column-major interleaves into AoS. The
        // order (a `storage_order_option<...>` — always compile-time) is a CONSTRUCTION-TIME VALUE
        // alone : it fixes the field axis' slot (the axes' arrangement) and the bundle's byte
        // geometry, both folded into the CARRIED axes and bundle — so the collection never stores
        // the order itself. A view over a collection source recovers the arrangement from the
        // source's stored axes (`source_order_of` in `collection_bag`), never from a stored
        // order. No separate layout vocabulary is needed.
        using order_t    = std::remove_cvref_t<decltype(order)>;

        // The flat element count is a `position_type` fact (the element-offset domain), read from
        // the shape's extent (a `size_type`) at the single element-count boundary.
        auto count       = static_cast<kwk::config::position_type>(shp.size());
        // The view : a carried accessor (a sub-view / field view carries the parent's assembled
        // view verbatim) ?: folded from the bag's addressing settings.
        auto accessor =
            get<__::pipeline>(bag).or_else([ & ] { return make_view_accessor(bag); }).value;

        // A product fill writes each leaf through the bundle's (standard) per-leaf address, but a
        // parametric read takes the curve — the two orderings disagree per leaf, so a parametric
        // product table cannot be populated (from a memory source or a collection callable) : it
        // borrows curve-ordered fibers. The uniform fill is a flat copy, so a uniform parametric
        // table keeps the storage-order source semantics. A direct callable table owns no region
        // at all, so it is never populated.
        using accessor_t = std::remove_cvref_t<decltype(accessor)>;
        if constexpr(accessor_t::parametric_sink && owns_region_of<Bag> &&
                     (decltype(src)::has_value ||
                      (collection_table_of<Bag> && decltype(gen_opt)::has_value)) &&
                     is_product)
          KWK_ERROR("[KWK] - a parametric product table cannot be populated : the per-leaf fill "
                    "is standard, the read is curve-ordered");

        // ONE construction path for every kind : `make_topology` is the value-level twin of
        // `as_topology_t` — a product kind yields the `make_bundle` bundle (one fiber per
        // flattened leaf at its SoA/AoS origin), a uniform (scalar) kind yields the single bare
        // fiber (origin 0). The region's byte size is the space's `region_bytes` fact. A sub-view
        // / field view carries the parent's re-based topology verbatim (a borrowed region, never
        // owned — its byte size is irrelevant, 0) : the dispatch is then skipped.
        auto topo   = get<__::topology>(bag);
        auto bundle = topo.value_or(kwk::make_topology<element_e, order_t, shapetype>(count));
        std::size_t byte_size = 0;
        if constexpr(!decltype(topo)::has_value)
          byte_size = kwk::region_bytes<element_e, order_t, shapetype>(count);
        // The axes are a property of the space, stored in the component pack — never rebuilt at
        // the read site : a field view (or a sub-view of one) keeps the parent's axes carried in
        // the bag (a leaf-only kind cannot re-derive the parent's multi-leaf record geometry),
        // every other space derives them from its (kind, shape, order) once, here.
        auto space_axes = get<__::axes>(bag)
                              .or_else([ & ] { return kwk::__::axes_of<element_e, order_t> {}; })
                              .value;
        return build_layout<std::remove_cvref_t<decltype(kind)>,
                            shapetype,
                            stridetype,
                            order_t,
                            std::remove_cvref_t<decltype(accessor)>,
                            std::remove_cvref_t<decltype(bundle)>,
                            std::remove_cvref_t<decltype(space_axes)>>(
            kind, shp, stride, accessor, bundle, space_axes, count, byte_size);
      }

      // The function-backed pack : the callable option IS the value sink — the pack owns no
      // storage at all (a separate one would duplicate the empty base and make the
      // `->storage()` / `->generator()` lookups ambiguous).
      template<typename Bag, typename Lay>
      static constexpr auto make_function_pack(Bag const& bag, Lay lay)
      {
        auto gen_opt = get<kwk::callable>(bag);
        return kwk::collection {
            kwk::layout {lay.shp, lay.stride},
            KWK_FWD(lay.bundle),
            KWK_FWD(lay.space_axes),
            KWK_FWD(lay.accessor),
            gen_opt.value,
            KWK_FWD(lay.kind)
        };
      }

      // The fresh-region fill : lay the source's bytes out into a freshly-owned region, each
      // source face on its own terms — an initializer list (no layout, no borrowable region),
      // a product memory source (a per-field pointer product or a pointer to records — no
      // borrowable kiwaku layout), a uniform source (a single contiguous fiber — the source's
      // bytes are the table's bytes, copied raw), a product collection (the flat double
      // readout through the source's own topology at the rebase offset), or a function-backed
      // source (the flat fill). Every fill is layout-agnostic on the source side and accessor-
      // independent : the table carries the source's pipeline and reads through it.
      template<typename Bag, typename Storage, typename Lay>
      static constexpr void fill_fresh_region(Bag const& bag, Storage& storage, Lay& lay)
      {
        using element_e            = typename Lay::element_e;
        constexpr bool owns_region = owns_region_of<Bag>;

        auto const     src         = get<kwk::source>(bag);
        auto const     gen_opt     = get<kwk::callable>(bag);

        using src_t                = source_slot_t<decltype(src)>;
        constexpr bool has_src     = !std::is_same_v<src_t, void>;
        constexpr bool is_il       = is_initializer_list_source_v<src_t>;
        constexpr bool is_coll     = is_collection_source_option<src_t>;
        constexpr bool is_prod_mem = Lay::is_product && has_src && !is_coll && !is_il;
        constexpr bool is_unif_mem = has_src && !is_il && !is_coll && !Lay::is_product;

        // An initializer-list source fills the fresh region straight from the list.
        if constexpr(owns_region && is_il)
          fill_initializer_list<element_e>(storage, lay.bundle, lay.space_axes, lay.shp, src.value);

        // A product memory source fills through the bundle's per-leaf address.
        if constexpr(owns_region && is_prod_mem)
          fill_product_memory(
              storage, lay.bundle, lay.space_axes, lay.shp, source_pointer(src.value), lay.count);

        // A uniform source's region IS its single contiguous fiber : the source's bytes are the
        // table's bytes — a raw byte copy (a shifted / quantized / associative read resolves
        // after the fill), const-aware (a const kind's constness lands in the fiber, the blob
        // is always writable, so the bytes copy either way).
        if constexpr(owns_region && is_unif_mem)
          std::memcpy(storage.data(), source_pointer(src.value), lay.byte_size);

        // A product table over a collection source : the flat double readout (each leaf read
        // from the source's own topology at the rebase offset, written through the
        // destination bundle's per-leaf address) — layout-agnostic on BOTH sides, correct for
        // any pipeline, any offset and any (re-)tiling. A position copy through the source's
        // own view would mis-address a BLOCKED layout : the re-based view re-derives its axes
        // over the merged shape, and a blocked per-leaf byte address is not linear in the flat
        // record index.
        if constexpr(owns_region && is_coll)
          fill_collection_product(storage,
                                  lay.bundle,
                                  lay.space_axes,
                                  lay.shp,
                                  src.value,
                                  rebase_offset_of(bag),
                                  lay.count);

        // A function-backed source : the flat fill — the callable read at each flat index (its
        // offset already re-based into the packed callable). The table carries the source's
        // pipeline and reads through it, so the flat fill is correct for every pipeline.
        if constexpr(owns_region && collection_table_of<Bag> && decltype(gen_opt)::has_value)
          fill_callable<element_e>(
              storage, lay.bundle, lay.space_axes, lay.shp, gen_opt.value.generator(), lay.count);
      }

      // The memory-backed pack : make the storage the bag's source selects, populate a
      // freshly-owned region, assemble the pack.
      template<typename Bag, typename Lay>
      static constexpr auto make_memory_pack(Bag const& bag, Lay lay)
      {
        using element_e            = typename Lay::element_e;
        using shapetype            = typename Lay::shapetype;
        using stridetype           = typename Lay::stridetype;
        using order_t              = typename Lay::order_t;
        constexpr bool owns_region = owns_region_of<Bag>;

        // A borrowed view over a per-field pointer source anchors its single region at the
        // first field's pointer — gate the remaining fields' canonicality before the anchor is
        // taken (an owning table copies instead, so its pointers may live anywhere).
        auto const     src         = get<kwk::source>(bag);
        if constexpr(!owns_region && Lay::is_product && decltype(src)::has_value)
          if constexpr(kumi::concepts::product_type<decltype(source_pointer(src.value))>)
            check_pointer_source(lay.bundle, source_pointer(src.value));

        auto storage = make_storage<element_e, shapetype, stridetype, order_t>(bag, lay.byte_size);
        fill_fresh_region(bag, storage, lay);

        // Assemble the pack (moving the storage and the layout members). The finder slot marks
        // an associative space.
        auto finder = get<kwk::finder>(bag);
        if constexpr(decltype(finder)::has_value)
          return kwk::collection {
              KWK_FWD(storage),
              kwk::layout {lay.shp, lay.stride},
              KWK_FWD(lay.bundle),
              KWK_FWD(lay.space_axes),
              KWK_FWD(lay.accessor),
              finder.value,
              KWK_FWD(lay.kind)
          };
        else
          return kwk::collection {
              KWK_FWD(storage),
              kwk::layout {lay.shp, lay.stride},
              KWK_FWD(lay.bundle),
              KWK_FWD(lay.space_axes),
              KWK_FWD(lay.accessor),
              KWK_FWD(lay.kind)
          };
      }

      // The ordered monadic derivation : one bag -> the component pack. The layout is folded
      // once (`derive_layout`), then the pack is assembled by the space's value source : a
      // callable that IS the value sink (a `generator`, a direct `kwk::table(kwk::callable =
      // f)`) owns no storage at all ; an associative space keeps the (writable) memory storage
      // beside the finder that addresses it ; a plain indexable space is the memory pack alone.
      // Every pack carries the space's axes — derived in the layout, kept from the parent by
      // a field view (a leaf-only kind cannot re-derive the parent's multi-leaf record
      // geometry).
      template<typename Bag> static constexpr auto build(Bag const& bag)
      {
        auto lay = derive_layout(bag);

        if constexpr(decltype(get<kwk::callable>(std::declval<Bag const&>()))::has_value &&
                     !collection_table_of<Bag>)
          return make_function_pack(bag, lay);
        else return make_memory_pack(bag, lay);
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
  constexpr __::builder_t builder {};
}
