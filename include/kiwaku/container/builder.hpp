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
#include <kiwaku/container/cells.hpp>
#include <kiwaku/memory/algorithms/copy.hpp>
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
#include <kiwaku/settings/callable.hpp>
#include <kiwaku/settings/layout.hpp>
#include <kiwaku/settings/accessor.hpp>
#include <kiwaku/settings/base_index.hpp>

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <utility>

namespace kwk
{
  namespace __
  {
    //! @ingroup kiwaku_developer_builder
    //! @brief Removes the leading axis, which counts the fields, from the shape of an initializer
    //!        list of records
    inline constexpr auto drop_field_axis = [](auto const& as_written)
    { return kwk::as_shape(kumi::pop_front(as_written.self())); };

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief Checks that the pointers of a source with one pointer per field are in one region

      The behavior is undefined unless each pointer is the first one plus the offset of its field in
      the bundle.

      @param bundle the bundle of the view.
      @param pointers the pointers of the source, one per field.
    **/
    //==================================================================================================================
    template<typename Bundle, kumi::concepts::product_type Pointers>
    constexpr void check_pointer_source(Bundle const& bundle, Pointers const& pointers)
    {
      auto const p0     = reinterpret_cast<std::byte const*>(kumi::get<0>(pointers));
      bool const misfit = [ & ]<std::size_t... I>(std::index_sequence<I...>)
      {
        return ((reinterpret_cast<std::byte const*>(kumi::get<I>(pointers)) !=
                 p0 + static_cast<std::ptrdiff_t>(bundle.template offset<I>())) ||
                ...);
      }(std::make_index_sequence<kumi::size_v<Pointers>> {});
      KIWAKU_ASSUME(
          !misfit,
          "[KIWAKU] - a borrowed view over a per-field pointer source requires one canonical "
          "region : every field's pointer must sit at the first field's address plus its "
          "bundle offset (separated allocations need an owning table)");
    }

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief Whether an array-of-structures view steps over an array of a record by the size of
             the record

      The step of the view is the size of the fields of the record and their padding. Every other
      interleaving gives `true`.

      @tparam Record the record of the view.
      @tparam Order the storage order of the view.
    **/
    //==================================================================================================================
    template<typename Record, typename Order>
    inline constexpr bool whole_record_v =
        !std::is_same_v<typename kwk::__::interleaving_of<Order>::type, kwk::aos> ||
        kwk::__::unit<Record, 0>(kwk::__::one_record {}) == sizeof(Record);

    template<typename E, typename Shp, typename Stride, typename Order>
    inline constexpr std::size_t static_region_bytes_v =
        kwk::region_bytes<E, Order>(Shp {}, Stride {});

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief Whether a table built without an allocator option stores its region inside the
             collection

      The value is `true` when the shape and the stride are fully static and the region has at most
      `kwk::config::stack_limit()` bytes.

      @tparam E the kind of the collection.
      @tparam Shp the type of the shape.
      @tparam Stride the type of the stride.
      @tparam Order the type of the storage order.
    **/
    //==================================================================================================================
    template<typename E, typename Shp, typename Stride, typename Order>
    inline constexpr bool inline_region_v = []
    {
      if constexpr(kwk::concepts::fully_static<Stride> && kwk::concepts::fully_static<Shp>)
        return static_region_bytes_v<E, Shp, Stride, Order> <= kwk::config::stack_limit();
      else return false;
    }();

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief Builds the storage of a memory-backed collection from its options

      A bag that owns its region gives a new blob. Its allocator is the allocator option of the bag.
      Without that option, it is a `kwk::stack_allocator` if the shape and the stride are static and
      the region has at most `kwk::config::stack_limit()` bytes, and `kwk::heap_allocator`
      otherwise.

      Any other bag gives a blob that borrows the pointer of its source, which is the pointer of the
      first field for a source with a pointer per field. The blob is writable if the pointee is not
      `const`. Only the selected case is instantiated, and a view instantiates no allocator.

      @tparam E the kind of the collection.
      @tparam Shp the type of the shape.
      @tparam Stride the type of the stride.
      @tparam Order the type of the storage order.
      @param bag the options of a collection that is not function-backed.
      @param byte_size the number of bytes of an owned region.
      @return the blob.
    **/
    //==================================================================================================================
    template<typename E,
             kwk::concepts::shape  Shp,
             kwk::concepts::stride Stride,
             typename Order,
             typename Bag>
    constexpr auto make_storage(Bag const& bag, std::size_t byte_size)
    {
      constexpr bool owns_region = owns_region_of<Bag>;

      if constexpr(owns_region)
      {
        constexpr bool has_allocator =
            decltype(get<kwk::allocator>(std::declval<Bag const&>()))::has_value;
        if constexpr(has_allocator)
        {
          using A = std::remove_cvref_t<decltype(get<kwk::allocator>(bag).value)>::element_type;
          return kwk::blob<A> {A {}, byte_size, __::kind_alignment_v<E>};
        }
        else
        {
          // Owning region without an allocator : inline when the geometry is fully static (sized
          // by the stride's cosize over the shape - a free embedding spans the cosize flat
          // elements, not the shape's count) and the region fits `kwk::config::stack_limit()`,
          // heap otherwise.
          if constexpr(inline_region_v<E, Shp, Stride, Order>)
          {
            using A = kwk::stack_allocator<static_region_bytes_v<E, Shp, Stride, Order>,
                                           __::kind_alignment_v<E>>;
            return kwk::blob<A> {};
          }
          else
            return kwk::blob<kwk::heap_allocator> {
                kwk::heap_allocator {}, byte_size, __::kind_alignment_v<E>};
        }
      }
      else
      {
        // Borrowed region : a `shallow_blob` at the source's pointer — a product anchors at its
        // first field, the pointee's constness selects the writability.
        auto const pointers = source_pointer(get<kwk::source>(bag).value);
        // The pointee's constness selects the writability (one mapping for the product's first
        // field and the bare pointer alike).
        auto const borrowed = [ & ]<typename P>(P* p)
        {
          if constexpr(std::is_const_v<std::remove_pointer_t<P>>)
            return kwk::blob<kwk::shallow_blob<false>> {reinterpret_cast<std::byte const*>(p)};
          else return kwk::blob<kwk::shallow_blob<true>> {reinterpret_cast<std::byte*>(p)};
        };
        if constexpr(kumi::concepts::product_type<std::remove_cvref_t<decltype(pointers)>>)
          return borrowed(kumi::get<0>(pointers)); // a product anchors at its first field
        else return borrowed(pointers);
      }
    }

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief Builds the pipeline of a collection from its addressing options

      The pipeline has, in this order:
        - the stage of the `kwk::continuous` option, when the bag has one.
        - the stage of the `kwk::boundary` option, when the bag has one.
        - the sink of the `kwk::traversal` option, `kwk::affine` without one.
        - a base stage, when the `kwk::base_index` option is not 0.

      @param bag the options.
      @return the pipeline.
    **/
    //==================================================================================================================
    template<typename Bag> constexpr auto make_view_accessor(Bag const& bag)
    {
      // The addressing origin : `base_index` (0-based default) as the pipeline's base carrier — a
      // nonzero origin names its `base_t<N>` stage, 0 contributes nothing (`n` is a plain local —
      // a dependent nested name may not sit in a template argument list).
      auto const base  = get<kwk::base_index>(bag)
                             .transform(
                                 [ & ](auto const& b)
                                 {
                                  using opt_t             = std::remove_cvref_t<decltype(b)>;
                                  constexpr std::size_t n = opt_t::value;
                                  if constexpr(n != 0) return kumi::tuple {kwk::__::base_t<n> {}};
                                  else return kumi::tuple<> {};
                                 })
                             .value_or(kumi::tuple<> {});

      auto const sink  = get<kwk::traversal>(bag).value_or(kwk::affine);

      auto const chain = kumi::cat(get<kwk::continuous>(bag).as_tuple(),
                                   get<kwk::boundary>(bag).as_tuple(),
                                   kumi::tuple {sink},
                                   base);
      return kumi::apply(
          [](auto&&... s)
          { return kwk::pipeline<std::remove_cvref_t<decltype(s)>...>(KIWAKU_FWD(s)...); },
          chain);
    }

    // A table over a collection: a new owning region and the source's carried pipeline, the pack
    // route that fills a new region from a collection callable.
    template<typename Bag>
    inline constexpr bool collection_table_of =
        owns_region_of<Bag> && decltype(get<pipeline>(std::declval<Bag const&>()))::has_value;

    // Function-backed: the callable is the value sink, except for a `collection_table_of`, whose
    // new region is the flat fill of the source's callable.
    template<typename Bag>
    inline constexpr bool function_backed_of =
        decltype(get<kwk::callable>(std::declval<Bag const&>()))::has_value &&
        !collection_table_of<Bag>;

    // A step is a count of flat elements, non-negative by definition ; a wildcard step carries
    // no sign.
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

    // The embedding's cosize in the SIGNED 64-bit domain : 1 + sum_i (extent_i - 1) * step_i,
    // leaves widened to signed 64-bit and clamped, so a wide span cannot wrap `size_type`.
    template<typename Shp, typename Stride>
    constexpr std::int64_t embedding_cosize(Shp const& shp, Stride const& stride)
    {
      auto const widen = [](auto v)
      {
        using V = std::remove_cvref_t<decltype(v)>;
        if constexpr(kwk::is_wildcard_v<V>) return std::int64_t {0};
        else return static_cast<std::int64_t>(v);
      };
      // One term, clamped : only `em1 > 0 && s > INT64_MAX / em1` leaves the domain (the `em1 ==
      // -1` empty-axis case is exactly `-s`, and the overflow test would divide `INT64_MIN / -1`).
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

    // Cosize in the layout's `size_type` domain : a clamped cosize is out of it.
    constexpr bool embedding_cosize_in_domain(std::int64_t cosize)
    {
      return cosize >= 0 && cosize < std::numeric_limits<std::int64_t>::max() &&
             std::in_range<kwk::config::size_type>(cosize);
    }

    // The flat depth-first leaf REFERENCE tuple of a (possibly nested) product lvalue : the
    // lvalue itself (a single-reference tuple) for a scalar — the `leaf_refs_of` twin a scalar
    // leaf can feed. The references alias the source's live storage, so a `build_nested` over
    // them yields a nested product that still aliases the source once the reader returns : the
    // face's read is a view, never a reference into a dead local (the value twin would dangle).
    template<typename V> constexpr auto flat_leaf_refs_of(V const& v)
    {
      using V0 = std::remove_cvref_t<V>;
      if constexpr(kumi::concepts::product_type<V0>) return kwk::__::leaf_refs_of<V0>(v);
      else return kumi::tuple<std::add_lvalue_reference_t<V0 const>> {v};
    }

    // Flat cat of a product's per-fetch leaf references : the fetcher must return a REFERENCE to
    // the fetch's live source value (a prvalue return would bind a dead temporary and dangle).
    template<std::size_t N, typename FieldAt> constexpr auto field_leafs_of(FieldAt const& field_at)
    {
      return [ & ]<std::size_t... I>(std::index_sequence<I...>)
      {
        // The contract as a hard error, not a silent dangle — hence the `-> decltype(auto)`
        // on the fetchers.
        static_assert(
            (std::is_reference_v<decltype(field_at.template operator()<I>())> && ...),
            "field_leafs_of: the fetcher must return a reference to the fetch's live source "
            "value (a prvalue return dangles the leaf-reference tuple)");
        return kumi::cat(flat_leaf_refs_of(field_at.template operator()<I>())...);
      }(std::make_index_sequence<N> {});
    }

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief Derives the source option of a view that starts at an offset of a scalar collection

      A function-backed source gives its callable, shifted by `off`. A memory-backed source gives
      its pointer, moved by `off` elements of its kind. The result is empty without an offset and
      for a source of records.

      @tparam Rebase whether the options name an offset.
      @param col the source collection.
      @param off the offset, a flat number of elements along the stride of the source.
      @return a tuple of the option, or an empty tuple.
    **/
    //==================================================================================================================
    template<bool Rebase, typename ColRef>
      requires kwk::__::collection_like<std::remove_cvref_t<ColRef>>
    [[nodiscard]] constexpr auto rebased_value_source(ColRef&& col, kwk::config::position_type off)
    {
      using Col    = std::remove_cvref_t<ColRef>;
      using kind_t = source_components<Col>::kind_t;

      if constexpr(!Rebase || kumi::concepts::product_type<kind_t>) return kumi::tuple<> {};
      else if constexpr(kwk::__::collection_function_backed_v<Col>)
        return kumi::tuple {
            kwk::callable = __::offset_callable<std::remove_cvref_t<decltype(col->generator())>> {
                                                                                                  col->generator(), off}
        };
      else
      {
        // The re-point, in the collection's own byte geometry : the element-size walk (a leaf-only
        // kind — a uniform space or a field view — paces its own element).
        auto const shift = static_cast<std::size_t>(off) * sizeof(kind_t);
        return kumi::tuple {kwk::__::pointer_option {col->storage().data() + shift}};
      }
    }

    //! @ingroup kiwaku_developer_builder
    //! @brief Computes the flat slot of the region at which a collection of records starts
    template<kwk::__::collection_like Col> constexpr std::size_t first_slot(Col const& col)
    {
      return kwk::__::slot_at<typename source_components<Col>::kind_t>(
          col->region().levels(), col->topology().template offset<0>());
    }

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief Derives the bundle option of a view over a collection of records

      Without an offset, the bundle is the one of the source. With one, each origin moves by the
      byte step of its leaf from the first slot of the source to the slot `off` after it. The result
      is empty for a table, and when the source is scalar or function-backed.

      @tparam Rebase whether the options name an offset.
      @tparam OwnsRegion whether the built collection owns its region.
      @param col the source collection.
      @param off the offset, in flat slots of the region of the source.
      @return a tuple of the option, or an empty tuple.
    **/
    //==================================================================================================================
    template<bool Rebase, bool OwnsRegion, typename ColRef>
      requires kwk::__::collection_like<std::remove_cvref_t<ColRef>>
    [[nodiscard]] constexpr auto rebased_product_bundle(ColRef&&                   col,
                                                        kwk::config::position_type off)
    {
      using Col    = std::remove_cvref_t<ColRef>;
      using kind_t = source_components<Col>::kind_t;
      using topo_t = source_components<Col>::topo_t;

      if constexpr(!kumi::concepts::product_type<kind_t> || OwnsRegion ||
                   kwk::__::collection_function_backed_v<Col>)
        return kumi::tuple<> {};
      else if constexpr(!Rebase) return kumi::tuple {topology = col->topology()};
      else
      {
        auto const& topo  = col->topology();
        auto const  shift = [ & ]<std::size_t I>(kumi::index_t<I>)
        {
          auto const to = [ & ](std::size_t slot)
          { return col->region().template step<kind_t, I>(slot); };
          if constexpr(kwk::__::linear_region_v<Col>) return to(off);
          else return to(first_slot(col) + off) - to(first_slot(col));
        };
        return [ & ]<std::size_t... I>(std::index_sequence<I...>)
        {
          using view_t = kwk::bundle<kind_t,
                                     kwk::interleaving_t<topo_t>,
                                     __::fiber_t<kumi::element_t<I, kwk::leaves_t<kind_t>>>...>;
          return kumi::tuple {topology =
                                  view_t {(topo.template offset<I>() + shift(kumi::index<I>))...}};
        }(std::make_index_sequence<kwk::__::leaf_count_v<kind_t>> {});
      }
    }

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief Derives the region and the placement options of a view over a collection

      The region is the one of the source. The placement is the one of the source, unless the
      options already name one. A table takes neither, and a view takes only the components its
      source has.

      @tparam OwnsRegion whether the built collection owns its region.
      @tparam Merged the type of the options of the source merged with those of the user.
      @param col the source collection.
      @return a tuple of the options the view takes.
    **/
    //==================================================================================================================
    template<bool OwnsRegion, typename ColRef, typename Merged>
      requires kwk::__::collection_like<std::remove_cvref_t<ColRef>>
    [[nodiscard]] constexpr auto carried_space(ColRef&& col, Merged const&)
    {
      constexpr bool has_region = !OwnsRegion && requires { col->region(); };
      constexpr bool has_place  = !OwnsRegion && requires {
        col->placement();
      } && !decltype(get<kwk::__::placed>(std::declval<Merged const&>()))::has_value;
      auto const space = [ & ]
      {
        if constexpr(has_region) return kumi::tuple {kwk::__::of_region = col->region()};
        else return kumi::tuple<> {};
      }();
      auto const place = [ & ]
      {
        if constexpr(has_place) return kumi::tuple {kwk::__::placed = col->placement()};
        else return kumi::tuple<> {};
      }();
      return kumi::cat(space, place);
    }

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief Replaces, in the merged options, the components a view derives from its source

      The results of `rebased_value_source`, `rebased_product_bundle`, and `carried_space` replace
      the options of the same identifiers, and the other options are kept. The stride option is
      removed when the user names no stride and a shape of another type than the shape of the
      source.

      @tparam User the type of the options of the user.
      @param col the source collection, whose constness the pointer of the view keeps.
      @param merged the options of the source merged with those of the user.
      @return the options the collection is built from.
    **/
    //==================================================================================================================
    template<typename ColRef, typename User, typename Merged>
      requires kwk::__::collection_like<std::remove_cvref_t<ColRef>>
    [[nodiscard]] constexpr auto
    collection_transform(ColRef&& col, User const&, Merged const& merged)
    {
      using Col                  = std::remove_cvref_t<ColRef>;
      using shape_t              = source_components<Col>::shape_t;
      constexpr bool owns_region = owns_region_of<Merged>;
      constexpr bool rebase = decltype(get<kwk::offset>(std::declval<Merged const&>()))::has_value;
      auto const     off    = rebase_offset_of(merged);

      using merged_shp_t =
          std::remove_cvref_t<decltype(get<kwk::of_shape>(std::declval<Merged const&>()).value)>;
      auto const replaced =
          kumi::apply([](auto&&... f) { return kwk::options {KIWAKU_FWD(f)...}; },
                      kumi::cat(rebased_value_source<rebase>(col, off),
                                rebased_product_bundle<rebase, owns_region>(col, off),
                                carried_space<owns_region>(col, merged)));
      auto           out = right_merge(merged, replaced);

      // The stride drop : the user reshaped (a merged of_shape of a different type) without an
      // explicit of_stride — the new shape re-interprets the region canonically.
      constexpr bool stride_drop =
          decltype(get<kwk::of_shape>(std::declval<User const&>()))::has_value &&
          !decltype(get<kwk::of_stride>(std::declval<User const&>()))::has_value &&
          !std::is_same_v<merged_shp_t, shape_t>;
      if constexpr(stride_drop) return strip_fields<stride_id>(out);
      else return out;
    }

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief Checks that a view keeps the block levels of the region of its source

      The axes of the view shorter than a block stay in the block the view starts in, and the others
      step by whole blocks. The behavior is undefined otherwise. The check applies to a view of a
      memory-backed source whose region is not linear.

      @tparam OwnsRegion whether the built collection owns its region.
      @param col the source collection.
      @param shp the shape of the view.
      @param stride the stride of the view.
      @param off the offset of the view, in flat slots after the first slot of the source.
    **/
    //==================================================================================================================
    template<kwk::__::collection_like Col, bool OwnsRegion, typename Shp, typename Stride>
    constexpr void check_window(Col const&                 col,
                                Shp const&                 shp,
                                Stride const&              stride,
                                kwk::config::position_type off)
    {
      if constexpr(!OwnsRegion && !kwk::__::collection_function_backed_v<Col> &&
                   !kwk::__::linear_region_v<Col>)
        KIWAKU_ASSUME(
            kwk::__::keeps_levels(col->region().levels(), shp, stride, first_slot(col) + off),
            "[KIWAKU] - a view over a blocked (AoSoA / tiled) source must keep the source's block "
            "structure : an axis of the view runs from one block to the next");
    }

    //! @ingroup kiwaku_developer_builder
    //! @brief Accepts, without a check, a finder of another type than `lookup`
    template<typename Finder, kwk::concepts::shape Shp>
    constexpr void check_finder(Finder const&, Shp const&)
    {
    }

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief Checks that a `lookup` finder resolves every key, and its fallback, to an element

      The finder has at most as many keys as the collection has elements, and its fallback is less
      than that number of elements, unless the collection is empty. A finder with more keys than a
      static shape has elements does not compile, and the behavior is undefined in the other cases.

      @param finder the finder.
      @param shp the shape of the collection.
    **/
    //==================================================================================================================
    template<typename Key, std::size_t N, kwk::concepts::shape Shp>
    constexpr void check_finder(associative_option<lookup<Key, N>> const& finder, Shp const& shp)
    {
      auto const size = static_cast<std::size_t>(shp.size());
      if constexpr(kwk::concepts::fully_static<Shp>)
        static_assert(N <= static_cast<std::size_t>(Shp {}.size()),
                      "[KIWAKU] - a finder has more keys than its collection has elements");
      else
        KIWAKU_ASSUME(N <= size,
                      "[KIWAKU] - a finder has more keys than its collection has elements");
      KIWAKU_ASSUME(static_cast<std::size_t>(finder.fallback) < size || size == 0,
                    "[KIWAKU] - the fallback of a finder is below the size of its collection");
    }

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief Checks the options of a collection built over another collection

      The options of the user are checked for their compatibility with the source. The shape, the
      stride, and the offset of the built collection are checked for their fit in the region of the
      source. A check on the types of the options fails at compile time, and the behavior is
      undefined if a check on their values fails.

      @param col the source collection.
      @param user the options of the user, without the source.
      @param bag the merged options, after `collection_transform`.
    **/
    //==================================================================================================================
    template<kwk::__::collection_like Col, typename User, typename Bag>
    constexpr void check_collection_init(Col const& col, User const& user, Bag const& bag)
    {
      using kind_t              = source_components<Col>::kind_t;
      using shape_t             = source_components<Col>::shape_t;
      using order_t             = source_components<Col>::order_t;
      using acc_t               = source_components<Col>::acc_t;
      constexpr bool is_product = kumi::concepts::product_type<kind_t>;
      constexpr bool rebase     = decltype(get<kwk::offset>(std::declval<Bag const&>()))::has_value;
      constexpr bool owns_region = owns_region_of<Bag>;
      auto const     off         = rebase_offset_of(bag);

      // (a) The collection carries its own addressing : a single stage is not patchable, the whole
      // pipeline is the unit of replacement.
      constexpr bool disallowed_slot =
          decltype(get<kwk::boundary>(std::declval<User const&>()))::has_value ||
          decltype(get<kwk::traversal>(std::declval<User const&>()))::has_value ||
          decltype(get<kwk::continuous>(std::declval<User const&>()))::has_value ||
          decltype(get<kwk::base_index>(std::declval<User const&>()))::has_value ||
          decltype(get<kwk::callable>(std::declval<User const&>()))::has_value ||
          decltype(get<kwk::finder>(std::declval<User const&>()))::has_value;
      static_assert(
          !disallowed_slot,
          "[KIWAKU] - this option is not allowed over a collection source : the collection "
          "carries its own addressing (the whole pipeline is the unit of replacement)");

      // (b) A rebase over a parametric or key-addressed source : the curve over the sub-region is
      // not the source's curve restricted to the slice, and the finder maps keys into the
      // source's full flat space — a re-based window would resolve keys past its own region.
      static_assert(
          !(rebase && acc_t::parametric_sink),
          "[KIWAKU] - a parametric source cannot be re-based : the curve over a sub-region "
          "is not the source's curve restricted to the slice");
      static_assert(
          !(rebase && kwk::__::collection_associative_v<Col>),
          "[KIWAKU] - a key-addressed source cannot be re-based : the finder maps keys into "
          "the source's full flat space, not the re-based window");

      constexpr bool placed_source = requires { col->placement(); };
      static_assert(!(owns_region && placed_source),
                    "[KIWAKU] - a slice of a collection read along a curve is not a source of a "
                    "table");
      static_assert(!(placed_source &&
                      decltype(get<kwk::of_shape>(std::declval<User const&>()))::has_value &&
                      !decltype(get<kwk::__::placed>(std::declval<User const&>()))::has_value),
                    "[KIWAKU] - a view of a slice of a collection read along a curve keeps the "
                    "shape of the slice");

      // (c) The kind is the collection's : a user `kwk::as<...>` must name the source's element.
      if constexpr(decltype(get<kwk::kind>(std::declval<User const&>()))::has_value)
      {
        using user_kind_t = std::remove_cvref_t<decltype(get<kwk::kind>(user).value)>::element_type;
        static_assert(std::is_same_v<user_kind_t, kind_t>,
                      "[KIWAKU] - the collection source's kind is fixed : kwk::as<...> over a "
                      "collection must name the source's element type");
      }

      // (d) The storage order is the collection's : a view / table over it borrows the source's,
      // matched by the stored type (a layout that matched no preset order stores its explicit
      // order — no escape).
      if constexpr(decltype(get<kwk::storage_order>(std::declval<User const&>()))::has_value)
      {
        using user_order_t = std::remove_cvref_t<decltype(get<kwk::storage_order>(user).value)>;
        static_assert(
            std::is_same_v<user_order_t, order_t>,
            "[KIWAKU] - the collection source's storage order is fixed : a view / table over "
            "a collection borrows the source's order");
      }

      // (e) A reshape without an explicit of_stride needs a flat, non-parametric base (no tiles,
      // no per-field fibers) : the canonical walk over a blocked region is not a flat one. A
      // stride-carrying bag is exempt — the sub-view slices (their of_shape always rides an
      // of_stride, the slice pacing the base's blocks) and an explicit free embedding names its
      // own walk, bounded by the span check against the source's flat region.
      if constexpr(decltype(get<kwk::of_shape>(std::declval<User const&>()))::has_value &&
                   !decltype(get<kwk::of_stride>(std::declval<User const&>()))::has_value)
      {
        using user_shp_t         = std::remove_cvref_t<decltype(get<kwk::of_shape>(user).value)>;
        using flat_shape_t       = decltype(kumi::flatten_all(std::declval<shape_t const&>()));
        constexpr bool flat_base = kumi::size_v<shape_t> == kumi::size_v<flat_shape_t>;
        static_assert(
            std::is_same_v<user_shp_t, shape_t> || (flat_base && !acc_t::parametric_sink),
            "[KIWAKU] - a reshape over a collection source needs a flat base (no tiles, no "
            "per-field fibers)");
      }

      // The source's canonicality, checked once : a table (f) must borrow it, a raw re-base (g)
      // must not offset or re-shape over a non-canonical walk.
      auto const non_canonical = col->stride() != kwk::to_stride(col->shape(), col->order());

      // (f) A table needs a canonical source : the stored stride is the canonical one over the
      // stored shape in the stored order — the source's own descriptor, a custom order's
      // permutation included (a fully static source's stored value is its type's constant, so
      // one runtime check covers the static and the dynamic geometry). A view borrows the
      // layout verbatim (a non-canonical borrow is a valid free embedding).
      if constexpr(owns_region)
        KIWAKU_ASSUME(!non_canonical,
                      "[KIWAKU] - a table over a collection source requires the source laid out in "
                      "its canonical stride");

      // (g) A re-shape, or a raw offset over a scalar, of a non-canonical source : the offset's
      // element walk and the re-shape's canonical re-interpretation both cross the source's gaps,
      // its padding or the sibling fields' bytes. A strided source's flat domain is not
      // element-contiguous (a field view's cosize spans the other fields' blocks). A product keeps
      // its stride under an offset alone. A stride-carrying bag is exempt : the slicer
      // dots its offset against the source's own stride and names the sub-stride, so its walk
      // stays inside the window. A no-op re-base (offset 0, same shape) borrows the layout
      // verbatim.
      if constexpr(!owns_region &&
                   !decltype(get<kwk::of_stride>(std::declval<User const&>()))::has_value)
      {
        // Re-shape : the merged of_shape is a different type from the source's (the merged bag
        // always carries the resolved of_shape, so this reads the effective, not the user's, type).
        using merged_shp_t =
            std::remove_cvref_t<decltype(get<kwk::of_shape>(std::declval<Bag const&>()).value)>;
        constexpr bool reshaped = !std::is_same_v<merged_shp_t, shape_t>;
        KIWAKU_ASSUME(
            !((reshaped || (!is_product && off != 0)) && non_canonical),
            "[KIWAKU] - a re-shape or an offset over a strided (non-canonical) source is refused : "
            "the canonical walk would cross the source's gaps, slice the source instead");
      }

      // The region of the source : its flat span. A gapped base spans the cosize of its stride, not
      // the count of its shape.
      auto const source_flat = static_cast<std::size_t>(col->layout().cosize());
      // The offset runs past the region : the guard precedes the (unsigned) subtraction.
      KIWAKU_ASSUME(off <= source_flat,
                    "[KIWAKU] - the offset runs past the source collection's region");
      auto const available_count = source_flat - off;

      auto const shp             = get<kwk::of_shape>(bag).value;
      // The view's span : the merged (effective) stride's cosize over the merged shape — the
      // carried of_stride ?: the canonical over the merged shape in the merged order.
      auto const order           = get<kwk::storage_order>(bag).value_or(kwk::order::row_major);
      auto const stride          = get<kwk::of_stride>(bag).value_or(kwk::to_stride(shp, order));
      auto const span            = static_cast<std::size_t>(stride.cosize(shp));

      check_window<Col, owns_region>(col, shp, stride, off);

      // A product keeps the source's record count (the old fit's exactness, non-rebase only) ;
      // the span bounds the rest.
      if constexpr(!rebase && is_product)
        KIWAKU_ASSUME(
            shp.size() == col->shape().size(),
            "[KIWAKU] - a product view / table keeps the source collection's record count");
      auto const required =
          owns_region ? static_cast<kwk::config::position_type>(shp.size()) : span;
      KIWAKU_ASSUME(required <= available_count,
                    "[KIWAKU] - the region does not fit the source collection's region");
    }

    template<typename Kind, typename Shape, typename Reader> struct source_face
    {
      using value_type                  = Kind;
      using source_type                 = void;
      static constexpr std::size_t ndim = Shape::flat_ndim;

      Shape                        shp;
      Reader                       read;

      [[nodiscard]] constexpr auto kind() const noexcept { return kwk::as<value_type>(); }
      [[nodiscard]] constexpr auto shape() const noexcept { return shp; }
      [[nodiscard]] constexpr auto operator->() const noexcept { return this; }

      template<kwk::concepts::arithmetic_value... Is>
      [[nodiscard]] constexpr auto operator[](Is... is) const
      {
        return read(kumi::tuple {is...});
      }
    };

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief Constructs the elements of a table from the elements of a source, one by one

      The element at a position is read from `face` at that position, and constructed at the slot
      that `canon` gives to the position. The slot is written through the topology of the table,
      and its accessor is not called.

      @param coll the table, whose elements are not constructed yet.
      @param face the source, read as `face[i...]` with the coordinates of an element.
      @param canon the stride that gives the slot of a position in the table.
    **/
    //==================================================================================================================
    template<typename Coll, typename Face, typename Canon>
    constexpr void flat_fill(Coll& coll, Face const& face, Canon const& canon)
    {
      __::build_cells(coll,
                      canon,
                      [ & ](auto const& make, auto slot, auto... idxs)
                      {
                        auto const in_p = face[ idxs... ];
                        if constexpr(kumi::concepts::product_type<typename Coll::value_type>)
                          kumi::for_each([ & ](auto& d, auto const& s) { make(d, s); },
                                         __::cell_refs(coll, slot),
                                         kwk::__::leaf_refs_of<typename Coll::value_type>(in_p));
                        else
                          kumi::for_each([ & ](auto& d) { make(d, in_p); },
                                         __::cell_refs(coll, slot));
                      });
    }

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief Returns the type of the single pointer of a source, as a `std::type_identity`

      The type is `void` for a source without a `source_pointer` overload, such as an initializer
      list, and for a source with one pointer per field.

      @tparam Src the type of the source.
    **/
    //==================================================================================================================
    template<typename Src> constexpr auto raw_pointer_of()
    {
      using s_t = std::remove_cvref_t<Src>;
      if constexpr(!requires { source_pointer(std::declval<s_t const&>()); })
        return std::type_identity<void> {};
      else
      {
        using p_t = std::remove_cvref_t<decltype(source_pointer(std::declval<s_t const&>()))>;
        if constexpr(kumi::concepts::product_type<p_t>) return std::type_identity<void> {};
        else return std::type_identity<p_t> {};
      }
    }
    template<typename Src> using raw_pointer_t = decltype(raw_pointer_of<Src>())::type;

    template<typename Bag>
    inline constexpr bool expiring_borrow_v = expiring_source_v<Bag> && !owns_region_of<Bag>;

    template<typename Bag>
    inline constexpr bool sourced_bag_v =
        decltype(get<kwk::source>(std::declval<Bag const&>()))::has_value ||
        decltype(get<kwk::callable>(std::declval<Bag const&>()))::has_value;

    template<typename Bag>
    inline constexpr bool backed_bag_v = owns_region_of<Bag> || sourced_bag_v<Bag>;

    template<typename Source, typename... Options>
    inline constexpr bool viewable_v =
        !expiring_source_v<std::remove_cvref_t<Source>> &&
        sourced_bag_v<decltype(kwk::options {std::declval<Source>(), std::declval<Options>()...})>;

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief The class of `kwk::builder`, the function object that builds a collection from a bag

      The call operator takes a bag that contains a source or a callable, or that owns its region.
      A bag without an owned region whose source is a temporary that owns its elements does not
      satisfy the constraint of the operator.
    **/
    //==================================================================================================================
    struct builder_t
    {
      // One option bag -> one collection, in steps :
      //   + source   : the `source` slot's payload — a family's base bag (every fact its
      //                `preprocess_source::from` knows), a collection source's held option ;
      //   + merge    : the base facts under the user's settings (right wins) ;
      //   + transform: the rebase re-anchoring (a no-op without a rebase) ;
      //   + check    : the collection's init validation — the option compatibility and the region
      //                fit, a construction error (not a type error) ;
      //   + derive   : the kind / shape / order / stride folds, once ;
      //   + assemble : `make_collection`.
      template<typename Bag>
        requires(!expiring_borrow_v<Bag> && backed_bag_v<Bag>)
      static constexpr auto operator()(Bag const& bag)
      {
        constexpr bool has_source =
            decltype(get<kwk::source>(std::declval<Bag const&>()))::has_value;
        constexpr bool rebase = decltype(get<kwk::offset>(std::declval<Bag const&>()))::has_value;
        if constexpr(has_source)
        {
          auto const& payload = get<kwk::source>(bag).value;
          auto const  user    = strip_fields<source_id>(bag);
          if constexpr(bag_holds_collection<Bag>)
          {
            // The collection carries its own facts : the builder assembles the base bag from its
            // public interface (`options()` — the PIMPL reads) and merges the user's settings over
            // it. `collection()` returns `C&` : bind a plain lvalue reference — a `const&` would
            // add constness and re-point a read-only borrow.
            auto&      col       = payload.collection();
            auto const base_bag  = col.options();
            auto const merged    = right_merge(base_bag, user);
            auto const final_bag = collection_transform(col, user, merged);
            check_collection_init(col, user, final_bag);
            return kumi::apply([ & ](auto&&... slots)
                               { return make_collection(final_bag, KIWAKU_FWD(slots)...); },
                               derive_layout(final_bag));
          }
          else
          {
            // A family source lends no region to re-anchor : the offset is a collection-source
            // fact.
            static_assert(!rebase,
                          "[KIWAKU] - kwk::offset needs a collection source to anchor against");
            // The family's base bag is the default, the user's settings merge over it.
            auto const merged = right_merge(payload, user);
            return kumi::apply([ & ](auto&&... slots)
                               { return make_collection(merged, KIWAKU_FWD(slots)...); },
                               derive_layout(merged));
          }
        }
        else
        {
          static_assert(!rebase,
                        "[KIWAKU] - kwk::offset needs a collection source to anchor against");
          // No source (a generator / allocator-only table) : the user's bag alone.
          return kumi::apply([ & ](auto&&... slots)
                             { return make_collection(bag, KIWAKU_FWD(slots)...); },
                             derive_layout(bag));
        }
      }

      // The kind fold : the merged bag's kind slot (the base bag's, a user's `kwk::as<K>`
      // overrides) ?: the callable's return type ?: real64.
      template<typename Bag> static constexpr auto fold_kind(Bag const& bag)
      {
        auto const gen_opt  = get<kwk::callable>(bag);
        auto const gen_kind = gen_opt.transform(
            [ & ](auto const& g)
            { return kwk::as<typename std::remove_cvref_t<decltype(g)>::value_type>(); });
        return get<kwk::kind>(bag).value_or(gen_kind.value_or(kwk::real64));
      }

      // The shape fold : the merged bag's of_shape slot (the base bag's, a user's overrides) ?:
      // the IL's as-written shape (its leading field axis dropped for a product kind) ?: the
      // callable's ?: the unknown single-element shape. An initializer-list source is checked
      // against the requested shape. The folded kind rides in : the product fact it carries.
      template<typename Bag, typename Kind>
      static constexpr auto fold_shape(Bag const& bag, Kind const&)
      {
        auto const explicit_shp   = get<kwk::of_shape>(bag);
        auto const src            = get<kwk::source>(bag);
        auto const gen_opt        = get<kwk::callable>(bag);

        using element_e           = typename std::remove_cvref_t<Kind>::element_type;
        constexpr bool is_product = kumi::concepts::product_type<element_e>;

        auto const     src_shape  = src.transform(
            [ & ](auto const& s)
            {
              using src_t = std::remove_cvref_t<decltype(s)>;
              if constexpr(is_initializer_list_source_v<src_t>)
              {
                auto as_written = shape_of(KIWAKU_FWD(s));
                if constexpr(is_product) return drop_field_axis(as_written);
                else return as_written;
              }
              else return kwk::__::shape_t {kwk::_}; // dead : the merged of_shape slot stands
            });
        // The callable's `shape_of` lives in `kwk::__` (not in the option's ADL set) : qualified.
        auto const gen_shape =
            gen_opt.transform([](auto const& g) { return kwk::__::shape_of(g); });

        auto shp = explicit_shp.value_or(
            src_shape.value_or(gen_shape.value_or(kwk::__::shape_t {kwk::_})));

        // The IL-source shape check : a product list's leading axis is its field count, its inner
        // lists must fit the requested shape's element COUNT, not its literal form (the fill is
        // layout-agnostic) — against the explicit shape when one is carried.
        src.transform(
            [ & ](auto const& s)
            {
              using src_t = std::remove_cvref_t<decltype(s)>;
              if constexpr(is_initializer_list_source_v<src_t>)
              {
                auto const as_written = shape_of(s);
                if constexpr(kumi::concepts::product_type<element_e>)
                  KIWAKU_ASSUME(
                      kumi::get<0>(as_written.self()) == kumi::size_v<element_e>,
                      "[KIWAKU] - initializer-list source field count must match the product "
                      "kind");
                if constexpr(explicit_shp.has_value)
                {
                  bool const fit =
                      kumi::concepts::product_type<element_e>
                          ? drop_field_axis(as_written).size() == explicit_shp.value.size()
                          : as_written == explicit_shp.value;
                  KIWAKU_ASSUME(fit,
                                "[KIWAKU] - initializer-list source must match the requested "
                                "shape");
                }
              }
              return s;
            });
        return shp;
      }

      // The stride fold and its checks : the merged bag's of_stride ?: the canonical over the
      // folded shape and order. An explicit of_stride is a free embedding — its gates (flat
      // depth, non-negative steps, cosize in domain, injectivity) run here, statically where the
      // stride is fully static, at runtime otherwise.
      template<typename Bag, typename Kind, typename Shp, typename Order>
      static constexpr auto
      fold_stride(Bag const& bag, Kind const&, Shp const& shp, Order const& order)
      {
        using element_e = typename std::remove_cvref_t<Kind>::element_type;
        using shp_t     = std::remove_cvref_t<Shp>;
        auto const stride =
            get<kwk::of_stride>(bag).or_else([ & ] { return kwk::to_stride(shp, order); }).value;
        using stridetype = std::remove_cvref_t<decltype(stride)>;

        static_assert(kumi::size_v<kumi::result::flatten_all_t<shp_t>> ==
                          kumi::size_v<kumi::result::flatten_all_t<stridetype>>,
                      "[KIWAKU] - an explicit of_stride must carry one step per shape dimension");

        constexpr bool explicit_of_stride =
            decltype(get<kwk::of_stride>(std::declval<Bag const&>()))::has_value;
        if constexpr(explicit_of_stride)
        {
          if constexpr(kwk::concepts::fully_static<stridetype>)
            static_assert(!has_negative_step(stridetype {}),
                          "[KIWAKU] - an explicit of_stride step is a count of flat elements, not "
                          "a negative offset");
          else
            KIWAKU_ASSUME(!has_negative_step(stride),
                          "[KIWAKU] - an explicit of_stride step is a count of flat elements, not "
                          "a negative offset");

          // A window of a collection may be empty under any stride. Elsewhere an empty extent is
          // one the user left unset, whose cosize under a non-canonical stride is out of the
          // domain.
          constexpr bool window = decltype(get<kwk::offset>(std::declval<Bag const&>()))::has_value;
          constexpr auto span_of = [](auto const& e, auto const& s)
          { return window && kwk::empty_domain(e) ? std::int64_t {0} : embedding_cosize(e, s); };
          auto const wide = span_of(shp, stride);
          if constexpr(kwk::concepts::fully_static<stridetype> &&
                       kwk::concepts::fully_static<shp_t>)
          {
            constexpr auto span = span_of(shp_t {}, stridetype {});
            static_assert(embedding_cosize_in_domain(span),
                          "[KIWAKU] - an explicit of_stride's cosize over the shape leaves the "
                          "layout's size domain");
          }
          else
            KIWAKU_ASSUME(embedding_cosize_in_domain(wide),
                          "[KIWAKU] - an explicit of_stride's cosize over the shape leaves the "
                          "layout's size domain");

          // A free embedding is injective : no two positions share a slot (a collision makes the
          // fill's last write silently win) — only a non-canonical embedding pays the walk. A
          // cosize-0 embedding has no positions : the walk is vacuous, and its buffer would be a
          // 0-byte allocation — a static empty shape makes the vacuity a compile-time fact.
          auto const     canon = kwk::to_stride(shp, order);
          constexpr bool static_empty =
              kwk::concepts::fully_static<shp_t> && kwk::empty_domain(shp_t {});
          if constexpr(!static_empty)
          {
            if(stride != canon && wide > 0)
            {
              // `wide` is positive by the gate above : the byte-count cast can't truncate.
              std::size_t const bytes = static_cast<std::size_t>(wide);
              char* const       seen  = static_cast<char*>(std::malloc(bytes));
              KIWAKU_ASSERT(
                  seen, "[KIWAKU] - the embedding's occupancy check could not allocate its buffer");
              std::memset(seen, 0, bytes);
              bool collision = false;
              // The lambda flags a collision, and the check runs after the walk. Every slot lands
              // in [0, cosize) by the gates above.
              for_each(
                  [ & ](auto... idxs)
                  {
                    auto const slot = positioned_dot(kumi::tuple {idxs...}, stride);
                    if(seen[ slot ]) collision = true;
                    else seen[ slot ] = 1;
                  },
                  shp);
              std::free(seen);
              KIWAKU_ASSUME(
                  !collision,
                  "[KIWAKU] - an explicit of_stride must not place two positions in one slot");
            }
          }
        }

        // The readout fit of the resolved stride over a source naming an element extent : a
        // BORROWED view's cosize over the merged shape must not run past the borrowed elements, nor
        // its whole blocks past the borrowed bytes. An OWNING table sizes its region by that
        // cosize, so the extent only has to contain the shape's element count.
        get<kwk::source>(bag).transform(
            [ & ](auto const& s)
            {
              using src_t           = std::remove_cvref_t<decltype(s)>;
              auto const required   = owns_region_of<Bag>
                                          ? static_cast<kwk::config::position_type>(shp.size())
                                          : static_cast<std::size_t>(stride.cosize(shp));
              auto const fit_extent = [ & ](std::size_t extent)
              {
                bool fits = required <= static_cast<kwk::config::position_type>(extent);
                if constexpr(!owns_region_of<Bag> && kumi::concepts::product_type<element_e>)
                  fits = fits && kwk::region_bytes<element_e, Order>(shp, stride) <=
                                     extent * sizeof(element_e);
                KIWAKU_ASSUME(
                    fits,
                    owns_region_of<Bag>
                        ? "[KIWAKU] - the source's region does not carry the shape's element "
                          "count"
                        : "[KIWAKU] - the stride's cosize over the shape runs past the "
                          "source's region");
              };
              if constexpr(requires { s.size(); }) fit_extent(s.size());
              else if constexpr(requires { src_t::size; }) fit_extent(src_t::size);
              return s;
            });
        return stride;
      }

      // The layout phase : fold the four missing layout slots. Every source's base bag already
      // carried its kind and shape into the merged bag's top-level slots, so no source-level fold
      // remains — except the IL's as-written shape, which its base bag leaves to the builder (the
      // rectangularity check runs on demand). The four folded values come back as a tuple : the
      // assembly reads them once, the bag is never re-merged.
      template<typename Bag> static constexpr auto derive_layout(Bag const& bag)
      {
        auto const kind   = fold_kind(bag);
        auto const shp    = fold_shape(bag, kind);
        // Storage order : explicit `kwk::storage_order` ?: row-major, folded once and stored as
        // the pack's last member (a view / table reads it back through `->order()`).
        auto const order  = get<kwk::storage_order>(bag).value_or(kwk::order::row_major);
        auto const stride = fold_stride(bag, kind, shp, order);
        return kumi::tuple {kind, shp, stride, order};
      }

      // A parametric read takes the curve's flat index straight as the region slot, so the
      // populated region must be the flat copy — only a canonical compact uniform table is.
      template<typename Element,
               typename Bag,
               typename Accessor,
               typename Shp,
               typename Stride,
               typename Order>
      static constexpr void
      parametric_check(Accessor const&, Shp const& shp, Stride const& stride, Order const& order)
      {
        auto const     canon = kwk::to_stride(shp, order);
        constexpr bool source_present =
            decltype(get<kwk::source>(std::declval<Bag const&>()))::has_value;
        constexpr bool gen_present =
            decltype(get<kwk::callable>(std::declval<Bag const&>()))::has_value;
        if constexpr(Accessor::parametric_sink && owns_region_of<Bag> &&
                     (source_present || (collection_table_of<Bag> && gen_present)))
        {
          static_assert(!kumi::concepts::product_type<Element>,
                        "[KIWAKU] - a parametric product table cannot be populated : the per-leaf "
                        "fill is standard, the read is curve-ordered");
          KIWAKU_ASSUME(
              stride == canon,
              "[KIWAKU] - a parametric table cannot be populated over a free embedding : the "
              "fill scatters the source to the strided slots, the read is curve-ordered");
        }
      }

      // The storage slot : the region the bag's source selects — a slot the pack leaves out for a
      // function-backed space, which owns no addressable region. `bundle` is the space's topology
      // (already resolved by `layout_part`) : it gates the per-field pointer source's
      // canonicality before the first field's anchor is taken (an owning table copies instead,
      // so its pointers may live anywhere).
      template<typename Element,
               typename Shapetype,
               typename Stridetype,
               typename Ordert,
               typename Bag,
               typename Shp,
               typename Stride,
               typename Bundle>
      static constexpr auto
      storage_part(Bag const& bag, Shp const& shp, Stride const& stride, Bundle&& bundle)
      {
        constexpr bool owns_region     = owns_region_of<Bag>;
        constexpr bool function_backed = function_backed_of<Bag>;

        if constexpr(function_backed) return kumi::tuple<> {};
        else
        {
          // The borrowed product view's pointer gate : one canonical region anchored at the
          // first field.
          if constexpr(!owns_region && kumi::concepts::product_type<Element>)
            get<kwk::source>(bag).transform(
                [ & ](auto const& s)
                {
                  auto const pointers = source_pointer(s);
                  if constexpr(kumi::concepts::product_type<
                                   std::remove_cvref_t<decltype(pointers)>>)
                    check_pointer_source(bundle, pointers);
                  else if constexpr(std::is_same_v<std::remove_cv_t<std::remove_pointer_t<
                                                       std::remove_cvref_t<decltype(pointers)>>>,
                                                   std::remove_cv_t<Element>>)
                    static_assert(whole_record_v<std::remove_cv_t<Element>, Ordert>,
                                  "[KIWAKU] - an AoS view of an array of records requires records "
                                  "made of their fields and padding alone");
                  return s;
                });

          // Byte size : `region_bytes` over the embedding, and 0 for a borrowed view, whose region
          // is never owned (a table re-derives its own bundle, so it never rides a carried topology
          // either).
          auto const byte_size =
              owns_region ? kwk::region_bytes<Element, Ordert>(shp, stride) : std::size_t {0};
          return kumi::tuple {make_storage<Element, Shapetype, Stridetype, Ordert>(bag, byte_size)};
        }
      }

      //================================================================================================================
      /**
        @ingroup kiwaku_developer_builder
        @brief Derives the region of a collection from its options

        The region is the one the options name, which a view takes from its source and a slice
        of a collection read along a curve from its table. Without it, a collection of records has
        the block levels of its storage order over its shape and its stride, and a scalar
        collection has no region.

        @tparam Element the kind of the collection.
        @tparam Ordert the type of the storage order.
        @param bag the options.
        @param shp the shape.
        @param stride the stride.
        @return a tuple of the region, or an empty tuple.
      **/
      //================================================================================================================
      template<typename Element, typename Ordert, typename Bag, typename Shp, typename Stride>
      static constexpr auto region_part(Bag const& bag, Shp const& shp, Stride const& stride)
      {
        constexpr bool product = kumi::concepts::product_type<Element>;
        if constexpr(decltype(get<__::of_region>(bag))::has_value)
          return kumi::tuple {get<__::of_region>(bag).value};
        else if constexpr(!product) return kumi::tuple<> {};
        else
        {
          using interleaving_t = typename __::interleaving_of<Ordert>::type;
          return kumi::tuple {
              __::region_t {__::make_levels<Element, interleaving_t>(shp, stride),
                            kumi::tuple<> {}}
          };
        }
      }

      //! @ingroup kiwaku_developer_builder
      //! @brief Reads the placement of a view from its options, as a tuple that is empty without
      //!        the option
      template<typename Bag> static constexpr auto placement_part(Bag const& bag)
      {
        if constexpr(decltype(get<__::placed>(bag))::has_value)
          return kumi::tuple {get<__::placed>(bag).value};
        else return kumi::tuple<> {};
      }

      // The layout slots : the (layout, topology, axes, accessor) quartet the pack assembles.
      // The three carry-or-derive components resolve the same way : a carried slot (a
      // sub-view / field view carries its parent's pipeline, and the topology of its region)
      // ?: derived — the accessor from the bag's addressing stages (`make_view_accessor`), the
      // bundle from the folded (kind, order, shape, stride), the axes from the shape.
      template<typename Element,
               typename Shapetype,
               typename Ordert,
               typename Bag,
               typename Shp,
               typename Stride,
               typename Order>
      static constexpr auto
      layout_part(Bag const& bag, Shp const& shp, Stride const& stride, Order const& order)
      {
        // The view : a carried `pipeline` ?: the bag's addressing stages.
        auto const accessor =
            get<pipeline>(bag).or_else([ & ] { return make_view_accessor(bag); }).value;
        parametric_check<Element, Bag>(accessor, shp, stride, order);

        // Topology : a carried `topology` (a view over a product collection / field view) ?:
        // `make_topology` over the embedding : the blocks and the per-leaf origins span its
        // strides, not the shape's count.
        auto bundle =
            get<topology>(bag)
                .or_else([ & ] { return kwk::make_topology<Element, Ordert>(shp, stride); })
                .value;
        // Axes : a carried parent's (field view) ?: derived from (kind, shape) once here.
        auto space_axes = get<of_axes>(bag).value_or(kwk::__::as_axes_t<Shapetype> {});
        return kumi::tuple {
            kwk::layout {shp, stride},
            KIWAKU_FWD(bundle),
            KIWAKU_FWD(space_axes),
            KIWAKU_FWD(accessor)
        };
      }

      // The callable slot (a function-backed space) — a slot the pack leaves out for a
      // memory-backed one.
      template<typename Bag> static constexpr auto generator_part(Bag const& bag)
      {
        constexpr bool function_backed = function_backed_of<Bag>;
        if constexpr(function_backed) return kumi::tuple {get<kwk::callable>(bag).value};
        else return kumi::tuple<> {};
      }

      // The single assembly of every space : the slot order is (storage, layout, bundle, axes,
      // accessor, finder, callable, kind, order), a component the space does not carry is left
      // out of the pack (the order always is carried — the folded storage order, stored once and
      // read back through `->order()`). A function-backed space owns no storage (a packed blob
      // would be dead weight) ; a space naming both a finder and a callable composes the two slots
      // at the read (the key resolves through the finder to a flat index, the callable computes
      // the value at it).
      template<typename Bag, typename Kind, typename Shp, typename Stride, typename Order>
      static constexpr auto make_collection(Bag const&    bag,
                                            Kind const&   kind,
                                            Shp const&    shp,
                                            Stride const& stride,
                                            Order const&  order)
      {
        using element_e  = typename std::remove_cvref_t<Kind>::element_type;
        using shapetype  = std::remove_cvref_t<Shp>;
        using stridetype = std::remove_cvref_t<Stride>;
        using order_t    = std::remove_cvref_t<Order>;

        auto layout      = layout_part<element_e, shapetype, order_t>(bag, shp, stride, order);
        auto storage     = storage_part<element_e, shapetype, stridetype, order_t>(
            bag, shp, stride, kumi::get<1>(layout));
        auto       base_space = region_part<element_e, order_t>(bag, shp, stride);
        auto       placement  = placement_part(bag);
        auto const finder     = get<kwk::finder>(bag).as_tuple();
        kumi::for_each([ & ](auto const& f) { check_finder(f, shp); }, finder);
        auto const gen      = generator_part(bag);
        // One assembly for every space : the parts are forwarded so the owning region moves into
        // the pack's bases (a heap blob is move-only ; the const finder / callable parts carry
        // copyable components).
        auto       pack     = kumi::cat(KIWAKU_FWD(storage),
                                        KIWAKU_FWD(base_space),
                                        KIWAKU_FWD(layout),
                                        KIWAKU_FWD(placement),
                                        KIWAKU_FWD(finder),
                                        KIWAKU_FWD(gen),
                                        kumi::tuple {kind},
                                        kumi::tuple {order});
        auto const assemble = [](auto&&... c) { return kwk::collection {KIWAKU_FWD(c)...}; };

        // The populate of the new region runs in the constructor of the collection : the placement
        // honors the space's embedding the same way every read does, and a populate that throws
        // leaves no collection whose destructor would run on the cells it did not build.
        if constexpr(owns_region_of<Bag>)
        {
          using coll_t        = decltype(kumi::apply(assemble, KIWAKU_FWD(pack)));
          auto const populate = [ & ](coll_t& coll)
          {
            populate_region<element_e, shapetype, stridetype, order_t>(
                bag, shp, stride, order, coll);
          };
          return kumi::apply([ & ](auto&&... c)
                             { return coll_t {__::populate_t {}, populate, KIWAKU_FWD(c)...}; },
                             KIWAKU_FWD(pack));
        }
        else return kumi::apply(assemble, KIWAKU_FWD(pack));
      }
      template<typename Element,
               typename Shapetype,
               typename Stridetype,
               typename Ordert,
               typename Bag,
               typename Shp,
               typename Stride,
               typename Order,
               typename Coll>
      static constexpr void populate_region(Bag const&    bag,
                                            Shp const&    shp,
                                            Stride const& stride,
                                            Order const&  order,
                                            Coll&         coll)
      {
        using element_e                = Element;
        using shapetype                = Shapetype;
        using stridetype               = Stridetype;
        auto const     canon           = kwk::to_stride(shp, order);
        auto const     src             = get<kwk::source>(bag);
        auto const     gen_opt         = get<kwk::callable>(bag);
        constexpr bool is_product      = kumi::concepts::product_type<element_e>;
        constexpr bool function_backed = function_backed_of<Bag>;
        constexpr bool owns_region     = owns_region_of<Bag>;
        // A fully static stride is its own type : canonicality is a type identity, so the
        // canonical / gapped side of the dispatch is decided at compile time and the dead
        // side never instantiates.
        constexpr bool static_stride   = kwk::concepts::fully_static<stridetype>;
        constexpr bool static_canonical =
            static_stride && std::is_same_v<stridetype, std::remove_cvref_t<decltype(canon)>>;

        if constexpr(owns_region)
        {
          auto const face_of = [ & ](auto reader)
          { return source_face<element_e, shapetype, decltype(reader)> {shp, reader}; };
          auto const populate_flat = [ & ]<typename Out>(Out& out, auto const& face)
          {
            if constexpr(static_canonical) flat_fill(out, face, canon);
            else if constexpr(static_stride) flat_fill(out, face, out->stride());
            else if(stride == canon) flat_fill(out, face, canon);
            else flat_fill(out, face, out->stride());
          };
          if constexpr(!function_backed)
          {
            using src_t             = source_slot_t<decltype(src)>;
            // A table over a function-backed collection : the carried source slot is inert (the
            // collection option rides along), the value comes off the packed generator.
            constexpr bool gen_fill = collection_table_of<Bag> && decltype(gen_opt)::has_value;
            if constexpr(gen_fill)
            {
              // The new region is the flat fill of the source's packed generator: the slot `f`
              // contains `gen(f)`, since the generator is a function of the flat slot and not of
              // the walk position.
              auto const gen    = gen_opt.value.generator();
              auto const reader = [ gen, stride ](auto const& pos)
              {
                auto const slot = __::positioned_dot(pos, stride);
                return gen(static_cast<kwk::config::position_type>(slot));
              };
              populate_flat(coll, face_of(reader));
            }
            else if constexpr(!std::is_same_v<src_t, void>)
            {
              // An owning table holds ONE value source : a byte region and a packed
              // callable are two — the double-spelled bag is a contradiction, not a
              // precedence.
              static_assert(
                  !gen_opt.has_value,
                  "[KIWAKU] - a table owns one value source : a byte region and a callable "
                  "are two (a function-backed table names its source, a region-backed "
                  "one its byte region)");
              auto const make_face = [ & ]()
              {
                using S = std::remove_cvref_t<src_t>;
                if constexpr(is_initializer_list_source_v<S>)
                {
                  // The initializer list's walk is its own nesting (row-major, the field axis
                  // dropped for a product kind) : read the position's walk index.
                  auto const list = src.value.list_;
                  if constexpr(kumi::concepts::product_type<element_e>)
                  {
                    auto const reader = [ list, canon ](auto const& pos)
                    {
                      auto const r = __::positioned_dot(pos, canon);
                      return kwk::__::build_nested<element_e, 0>(
                          field_leafs_of<kumi::size_v<element_e>>(
                              [ & ]<std::size_t I>() -> decltype(auto)
                              { return list.begin()[ I ].begin()[ r ]; }));
                    };
                    return face_of(reader);
                  }
                  else
                  {
                    using list_t = std::decay_t<decltype(list)>;
                    using list_val =
                        typename list_t::value_type; // hoisted : the dependent nested name in a
                                                     // template argument is the GCC-16 mismatch
                    if constexpr(is_initializer_list_v<list_val>)
                    {
                      auto const flat_shp = kumi::flatten_all(shp);
                      auto const e1       = static_cast<std::size_t>(
                          get<kumi::size_v<decltype(flat_shp)> - 1>(flat_shp));
                      auto const reader = [ list, canon, e1 ](auto const& pos)
                      {
                        auto const r = __::positioned_dot(pos, canon);
                        return list.begin()[ r / e1 ].begin()[ r % e1 ];
                      };
                      return face_of(reader);
                    }
                    else
                    {
                      auto const reader = [ list, canon ](auto const& pos)
                      {
                        auto const r = __::positioned_dot(pos, canon);
                        return list.begin()[ r ];
                      };
                      return face_of(reader);
                    }
                  }
                }
                else if constexpr(is_collection_source_option<S>)
                {
                  // The flat double readout : each leaf read from the source's own topology,
                  // at the canonical walk index anchored at the rebase offset.
                  auto const  off    = rebase_offset_of(bag);
                  auto const& col    = src.value.collection();
                  auto const  topo   = col->topology();
                  auto* const s_base = source_pointer(src.value);
                  using source_t     = std::remove_cvref_t<decltype(col)>;
                  if constexpr(kumi::concepts::product_type<typename source_t::value_type>)
                  {
                    auto const space  = col->region();
                    auto const reader = [ topo, space, s_base, off, canon ](auto const& pos)
                    {
                      auto const r = off + __::positioned_dot(pos, canon);
                      return topo(s_base, space, r);
                    };
                    return face_of(reader);
                  }
                  else
                  {
                    auto const reader = [ topo, s_base, off, canon ](auto const& pos)
                    {
                      auto const r = off + __::positioned_dot(pos, canon);
                      return topo(s_base, r);
                    };
                    return face_of(reader);
                  }
                }
                else
                {
                  // A memory source : a per-field pointer product (separated allocations), a
                  // pointer to records for a product kind, one contiguous fiber for a uniform one.
                  auto const sp = source_pointer(src.value);
                  if constexpr(kumi::concepts::product_type<std::remove_cvref_t<decltype(sp)>>)
                  {
                    // A fiber-bundle source : one pointer per field, the per-field reads walked to
                    // their leaves and re-nested to mirror the kind.
                    auto const lsrc   = kumi::flatten_all(sp);
                    auto const reader = [ lsrc, canon ](auto const& pos)
                    {
                      auto const r = __::positioned_dot(pos, canon);
                      return kwk::__::build_nested<element_e, 0>(
                          field_leafs_of<leaf_count_v<element_e>>(
                              [ & ]<std::size_t I>() -> decltype(auto)
                              { return kumi::get<I>(lsrc)[ r ]; }));
                    };
                    return face_of(reader);
                  }
                  else if constexpr(kumi::concepts::product_type<element_e>)
                  {
                    // An array-of-structures source : the record is read as its (kumi) product
                    // value, walked to its leaves by the copy's own leaf pairing.
                    auto const reader = [ sp, canon ](auto const& pos)
                    {
                      auto const  r = __::positioned_dot(pos, canon);
                      auto const* recs =
                          reinterpret_cast<std::remove_const_t<element_e> const*>(sp);
                      return recs[ r ];
                    };
                    return face_of(reader);
                  }
                  else
                  {
                    // One contiguous fiber : the element at the canonical walk index, in bytes
                    // (the byte offset is correct for either pointer flavor of the source).
                    auto const reader = [ sp, canon ](auto const& pos)
                    {
                      auto const  r = __::positioned_dot(pos, canon);
                      auto const* b =
                          reinterpret_cast<std::byte const*>(sp) +
                          static_cast<std::size_t>(r) * sizeof(std::remove_const_t<element_e>);
                      return *reinterpret_cast<std::remove_const_t<element_e> const*>(b);
                    };
                    return face_of(reader);
                  }
                }
              };
              constexpr bool associative = kwk::__::collection_associative_v<decltype(coll)>;
              // The fast fill is one raw copy of the source's contiguous element region : a single
              // (non-product) pointer — a pointer / array / range option, a re-pointed scalar
              // collection source — with a trivially copyable element. The raw pointer is detected
              // with a requires-form trait : a family without a `source_pointer` overload (an
              // initializer list) answers void instead of hard-failing.
              constexpr bool fast = !is_product &&
                                    !std::is_same_v<__::raw_pointer_t<src_t>, void> &&
                                    std::is_trivially_copyable_v<std::remove_const_t<element_e>>;
              auto const     raw_copy = [ & ](auto const* sp)
              {
                std::memcpy(coll->storage().data(),
                            sp,
                            static_cast<std::size_t>(shp.size()) *
                                sizeof(std::remove_const_t<element_e>));
              };
              if constexpr(associative)
              {
                // The finder maps the position operator's KEYS to slots, so the position-based
                // fill is not available here — the region is contiguous in flat slots.
                if constexpr(fast)
                {
                  raw_copy(source_pointer(src.value));
                }
                else
                {
                  // The element-wise flat-index fill : source element k in slot k, each lifetime
                  // started per slot — `flat_fill` does both.
                  flat_fill(coll, make_face(), canon);
                }
              }
              else if constexpr(fast)
              {
                // A raw contiguous element region : the canonical embedding is one raw copy of
                // the source's canonical walk ; the gapped one scatters it to the strided slots.
                if constexpr(static_canonical) raw_copy(source_pointer(src.value));
                else populate_flat(coll, make_face());
              }
              else
              {
                // The canonical / gapped dispatch is decided inside `populate_flat` : statically
                // for a fully static stride, a runtime check otherwise.
                populate_flat(coll, make_face());
              }
            }
            else __::default_construct_cells(coll);
          }
        }
      }
    };
  }

  //====================================================================================================================
  /**
    @ingroup container
    @brief The single construction authority for every KIWAKU collection

    A bag without an allocator whose source is a temporary owning range or collection does not
    compile.

    ## Example:
    @include doc/container.cpp
  **/
  //====================================================================================================================
  inline constexpr __::builder_t builder {};
}
