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
          // through the bundle's per-leaf byte offsets (their canonicality is checked in
          // `make_pack` before this point : a borrowed view has one region, so the fields must
          // be its canonical layout).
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
    // front gate (the quantizer, when the bag carries it), the boundary rule carried verbatim
    // (the option built once by `kwk::boundary = kwk::clamp`, a single construction authority),
    // and the traversal sink — the explicit `kwk::traversal` setting (a parametric
    // `kwk::morton` / `kwk::hilbert`, or `kwk::affine`), defaulting to the affine dot product.
    // The `base_index` origin is not a stage : it is the pipeline's base property, applied by
    // the pipeline before the first boundary (or folded into the affine sink's constant when no
    // boundary sits between the base and the sink). An absent stage contributes the empty tuple,
    // so `kumi::cat` assembles any combination.
    template<typename Bag> static constexpr auto make_view_accessor(Bag const& bag)
    {
      // The addressing origin : the `base_index` setting — `kwk::fortran_index` maps a 1-based
      // logical coordinate onto physical n - 1, `kwk::c_index` is the 0-based default. A nonzero
      // origin enters the pipeline as its base carrier (the trailing chain element, the frame's
      // base property); 0 elides it (no carrier keeps the 0-based chain's type).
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

      auto const base = []<std::size_t N>()
      {
        if constexpr(N != 0) return kumi::tuple {kwk::__::base_t<N> {}};
        else return kumi::tuple<> {};
      }.template operator()<origin>();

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

    struct builder_t
    {
      // The single construction contract : one option bag -> one collection, in three phases —
      // take the source's resolved properties, check the user's options are compatible with them,
      // and assemble the collection. Every source route shares the fold (`derive_layout`) and the
      // assembly (`make_pack`) ; they differ only in how the source's properties are taken.
      //
      // A bag whose `source` slot holds a COLLECTION is the special case : the collection already
      // carries its resolved options (its component pack), so the route takes them directly off
      // the collection's public interface — `collection_bag` re-expresses the collection's kind,
      // its recovered storage order, its shape and its own pipeline as a plain option bag, the
      // value source re-pointed at the built region — rather than extracting raw properties and
      // computing them as the byte-region sources do. The user's bag is gated against the
      // collection (`check_collection_source`), then merged over that taken bag (`right_merge`,
      // the user wins), the source field consumed, and the merged bag folded by the shared
      // `derive_layout` / `make_pack` assembly. The
      // route is read off the bag's `source` slot alone (`bag_holds_collection`), so the deduced
      // return type sees a single `make_pack` : a fall-through `make_pack(bag, ...)` would treat
      // the collection as a raw byte region at its origin, its accessor and storage order
      // re-derived from the user bag's defaults instead of the collection's carried pipeline and
      // recovered order.
      //
      // The signature constraint refuses a PARAMETRIC rebase (a collection source plus an
      // `offset`) : the curve over the sub-region is not the source's curve restricted to the
      // slice. The user-facing routes each reject it at their own signature (the factory's
      // `valid_options`, the partial-index / slicer `operator[]`) where the refusal is a soft
      // SFINAE diagnostic at the call site ; the constraint backstops the direct `kwk::builder`
      // call, the one route no other gate sees. A constraint — not a body `static_assert` — so
      // the refusal is SFINAE-soft and testable with `TTS_EXPECT_NOT_COMPILES`.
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
          return make_pack(merged, derive_layout(merged));
        }
        else
        {
          return make_pack(bag, derive_layout(bag));
        }
      }

      // The layout a bag folds into : the (kind, shape, order, stride, accessor, topology,
      // axes) the pack shares — the inference phase of the construction, with the element kind
      // and the (shape, stride, order, accessor) types it fixes.
      template<typename Kind,
               typename Shp,
               typename Stride,
               typename Order,
               typename Accessor,
               typename Bundle,
               typename Axes>
      struct build_layout
      {
        Kind     kind;
        Shp      shp;
        Stride   stride;
        Accessor accessor;
        Bundle   bundle;
        Axes     space_axes;

        using element_e                  = typename Kind::element_type;
        using shapetype                  = Shp;
        using stridetype                 = Stride;
        using order_t                    = Order;
        using accessor_t                 = Accessor;
        static constexpr bool is_product = kumi::concepts::product_type<element_e>;
      };

      // The layout phase : fold the bag into the (kind, shape, order, stride, accessor,
      // topology, axes) the pack shares. Every other fact the pack reads (the element count,
      // the byte size, the value source, the callable, the finder) is derived from the bag or the
      // folded layout itself.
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
        // (literally for a uniform list; on the inner record shape for a product list), and a
        // product list's leading (field) axis must equal the product kind's field count.
        if constexpr(decltype(src)::has_value)
        {
          using src_t = std::remove_cvref_t<decltype(src.value)>;
          if constexpr(is_initializer_list_source_v<src_t>)
          {
            auto as_written = shape_of(src.value);
            if constexpr(is_product)
            {
              // The leading axis is the field count : it must equal the product kind's field
              // count.
              if(kumi::get<0>(as_written.self()) != kumi::size_v<element_e>)
                KWK_ERROR(
                    "[KWK] - initializer-list source field count must match the product kind");
              // A product list is (field x record domain) and the inner lists are FLAT : they
              // span the whole record domain, so they must match the requested shape's element
              // COUNT, not its literal form — the fill is layout-agnostic (the flat index domain
              // is routed through the axes' byte formula under whatever shape the table carries).
              if constexpr(decltype(explicit_shp)::has_value)
                if(drop_field_axis(as_written).size() != explicit_shp.value.size())
                  KWK_ERROR("[KWK] - initializer-list source must match the requested shape");
            }
            else if constexpr(decltype(explicit_shp)::has_value)
              if(as_written != explicit_shp.value)
                KWK_ERROR("[KWK] - initializer-list source must match the requested shape");
          }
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
        // fiber (origin 0). A sub-view / field view carries the parent's re-based topology
        // verbatim : the dispatch is then skipped.
        auto topo   = get<__::topology>(bag);
        auto bundle = topo.value_or(kwk::make_topology<element_e, order_t, shapetype>(count));
        // The axes are a property of the space, stored in the component pack — never rebuilt at
        // the read site : a field view (or a sub-view of one) keeps the parent's axes carried in
        // the bag (a leaf-only kind cannot re-derive the parent's multi-leaf record geometry),
        // every other space derives them from its (kind, shape, order) once, here.
        auto space_axes =
            get<__::axes>(bag)
                .or_else([ & ] { return kwk::__::axes_of<element_e, shapetype, order_t> {}; })
                .value;
        return build_layout<std::remove_cvref_t<decltype(kind)>,
                            shapetype,
                            stridetype,
                            order_t,
                            std::remove_cvref_t<decltype(accessor)>,
                            std::remove_cvref_t<decltype(bundle)>,
                            std::remove_cvref_t<decltype(space_axes)>>(
            kind, shp, stride, accessor, bundle, space_axes);
      }

      // The component pack : the single assembly of every space. The pack has a fixed shape —
      // (storage, layout, bundle, axes, accessor, finder, callable, kind) — and the assembly
      // substitutes the empty slot marker for a component the space does not carry, so every
      // space is one unconditional `kwk::collection{...}`. The finder and the callable are
      // orthogonal slots : a memory-backed space packs the region `make_storage` selects and
      // reads its values from it ; a function-backed one packs the bag's callable as its value
      // sink and owns no storage at all (a packed blob would be dead weight, possibly an
      // allocation nothing reads) ; an associative space packs the bag's finder beside
      // whichever value backend it carries. A space naming both a finder and a callable is
      // associative AND function-backed : the key resolves through the finder to a flat index
      // and the callable computes the value at that index (the read composes the two slots).
      template<typename Bag, typename Lay> static constexpr auto make_pack(Bag const& bag, Lay lay)
      {
        using element_e            = typename Lay::element_e;
        using shapetype            = typename Lay::shapetype;
        using stridetype           = typename Lay::stridetype;
        using order_t              = typename Lay::order_t;
        constexpr bool owns_region = owns_region_of<Bag>;
        // A function-backed space : the bag's callable IS the value sink. The one exception
        // that still owns a region is the table over a function-backed collection source
        // (`collection_table_of`) : its fresh region is the flat fill of the source's callable,
        // so its pack is memory-backed.
        constexpr bool function_backed =
            decltype(get<kwk::callable>(std::declval<Bag const&>()))::has_value &&
            !collection_table_of<Bag>;

        auto const src     = get<kwk::source>(bag);
        // The region's element count (the element-offset domain) : the flat domain the fill and
        // the byte size both pace.
        auto const count   = static_cast<kwk::config::position_type>(lay.shp.size());

        // The storage slot : the region the bag's source selects (with the memory-backed work —
        // the borrowed-view pointer-source gate, the region's byte size), or the empty state (a
        // function-backed space owns no addressable region).
        auto       storage = [ & ]
        {
          if constexpr(function_backed) return __::no_storage {};
          else
          {
            // A borrowed view over a per-field pointer source anchors its single region at the
            // first field's pointer — gate the remaining fields' canonicality before the anchor
            // is taken (an owning table copies instead, so its pointers may live anywhere).
            if constexpr(!owns_region && Lay::is_product && decltype(src)::has_value)
              if constexpr(kumi::concepts::product_type<decltype(source_pointer(src.value))>)
                check_pointer_source(lay.bundle, source_pointer(src.value));

            // The byte size is the space's `region_bytes` fact — 0 when the bag carries a
            // re-based topology (a borrowed sub-view / field view, whose region is never owned,
            // the size irrelevant).
            std::size_t byte_size = 0;
            if constexpr(!decltype(get<__::topology>(std::declval<Bag const&>()))::has_value)
              byte_size = kwk::region_bytes<element_e, order_t, shapetype>(count);
            return make_storage<element_e, shapetype, stridetype, order_t>(bag, byte_size);
          }
        }();

        // The fresh-region fill : the single `kwk::fill` algorithm over the source's own kind —
        // an initializer list, a product memory source, a uniform region, a product collection
        // (the flat double readout at the rebase offset), or a function-backed source's packed
        // generator (the one case where the bag's `source` slot is absent : a function-backed
        // collection carries its value in the `callable` slot, and the table's fresh region is
        // the flat fill of that generator). Every fill is layout-agnostic on the source side and
        // accessor-independent : the table carries the source's pipeline and reads through it.
        if constexpr(!function_backed && owns_region)
        {
          auto const gen_opt = get<kwk::callable>(bag);
          using src_t        = source_slot_t<decltype(src)>;
          if constexpr(!std::is_same_v<src_t, void>)
          {
            // An owning table holds ONE value source : a byte region and a packed callable are
            // two. The double-spelling bag (a user naming both `source` and `callable` with an
            // explicit pipeline — the one shape that routes the callable to this fill) is a
            // contradiction, not a precedence : the function-backed table names its source, the
            // region-backed one its byte region.
            if constexpr(decltype(gen_opt)::has_value)
              KWK_ERROR("[KWK] - a table owns one value source : a byte region and a callable "
                        "are two (a function-backed table names its source, a region-backed "
                        "one its byte region)");
            kwk::fill(storage,
                      lay.bundle,
                      lay.space_axes,
                      lay.shp,
                      src.value,
                      rebase_offset_of(bag),
                      count);
          }
          else if constexpr(collection_table_of<Bag> && decltype(gen_opt)::has_value)
            kwk::fill(
                storage, lay.bundle, lay.space_axes, lay.shp, gen_opt.value.generator(), 0, count);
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

        // One assembly for every space : the fixed slot order, the empty state where absent
        // (moving the storage and the layout members).
        return kwk::collection {
            KWK_FWD(storage),
            kwk::layout {lay.shp, lay.stride},
            KWK_FWD(lay.bundle),
            KWK_FWD(lay.space_axes),
            KWK_FWD(lay.accessor),
            KWK_FWD(finder),
            KWK_FWD(gen),
            KWK_FWD(lay.kind)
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
