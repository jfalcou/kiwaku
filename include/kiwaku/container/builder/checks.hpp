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
#include <kiwaku/container/builder/topology.hpp>
#include <kiwaku/container/builder/source.hpp>
#include <kiwaku/utility/layout.hpp>
#include <kiwaku/utility/accessor.hpp>
#include <kiwaku/utility/topology.hpp>
#include <kiwaku/container/collection.hpp>
#include <kiwaku/settings/options.hpp>
#include <kiwaku/settings/kind.hpp>
#include <kiwaku/settings/source/collection_source.hpp>
#include <kiwaku/settings/allocator.hpp>
#include <kiwaku/settings/callable.hpp>
#include <kiwaku/settings/layout.hpp>
#include <kiwaku/settings/accessor.hpp>
#include <kiwaku/settings/base_index.hpp>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>

namespace kwk::__
{
  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Checks that the pointers of a source with one pointer per field are in one region

    A view over such a source stores the first pointer alone, and reads each field at the origin
    that its bundle gives to the field. `storage_part` calls the function for that view. A table
    copies the elements from each pointer, and its source is not checked.

    The function checks with a `KIWAKU_ASSUME` that each pointer is the first one plus the offset
    of its field in the bundle.

    @param bundle the bundle of the view.
    @param pointers the pointers of the source, one per field.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp check_pointer_source
  **/
  //====================================================================================================================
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

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Whether an array-of-structures view steps over an array of records by the record size

    The trait is `true` for every interleaving other than `kwk::aos`. An array-of-structures view
    steps by the size of the record's fields plus their padding. A class with a member that is
    not a field can be larger than this size, and the trait is then `false`, because the view
    does not step from one object of the array to the next.

    For a view whose source is a pointer to the record of its kind, `storage_part` checks the
    trait in a `static_assert`.

    @tparam Record the record of the view.
    @tparam Order the storage order of the view.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp account
    @snippet{trimleft} doc/developer/builder_internals.cpp whole_record_v
  **/
  //====================================================================================================================
  template<typename Record, typename Order>
  inline constexpr bool whole_record_v =
      !std::is_same_v<typename interleaving_of<Order>::type, kwk::aos> ||
      unit<Record, 0>(one_record {}) == sizeof(Record);

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Checks whether a stride has a negative step

    `fold_stride` refuses an explicit stride with a negative step, since a step is a number of
    flat elements. A wildcard step has no sign, and the function reads it as non-negative.

    @param stride the stride.
    @return `true` when a step is negative.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp has_negative_step
  **/
  //====================================================================================================================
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

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Computes the cosize of a stride over a shape as a `std::int64_t`

    The cosize is \f$1 + \sum_i (e_i - 1)\,s_i\f$ over the flat extents \f$e_i\f$ and the flat
    steps \f$s_i\f$, where a wildcard step is 0. Each partial sum saturates at the bounds of
    `std::int64_t`, and each term at its largest value, so a cosize past them does not wrap, and
    `fold_stride` refuses it through `embedding_cosize_in_domain`.

    @param shp the shape.
    @param stride the stride.
    @return the cosize, or a bound of `std::int64_t` when the cosize is past it.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp embedding_cosize
  **/
  //====================================================================================================================
  template<typename Shp, typename Stride>
  constexpr std::int64_t embedding_cosize(Shp const& shp, Stride const& stride)
  {
    auto const widen = [](auto v)
    {
      using V = std::remove_cvref_t<decltype(v)>;
      if constexpr(kwk::is_wildcard_v<V>) return std::int64_t {0};
      else return static_cast<std::int64_t>(v);
    };
    auto const prod = [](std::int64_t e, std::int64_t s)
    {
      auto const em1 = e - 1;
      if(em1 > 0 && s > std::numeric_limits<std::int64_t>::max() / em1)
        return std::numeric_limits<std::int64_t>::max();
      return em1 * s;
    };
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

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Checks whether a cosize computed by `embedding_cosize` is a valid cosize of a layout

    The cosize is valid when it is:
      - non-negative.
      - below the largest `std::int64_t`, which a saturated cosize reaches.
      - a value of `kwk::config::size_type`.

    @param cosize the cosize.
    @return `true` when the cosize is valid.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp embedding_cosize_in_domain
  **/
  //====================================================================================================================
  constexpr bool embedding_cosize_in_domain(std::int64_t cosize)
  {
    return cosize >= 0 && cosize < std::numeric_limits<std::int64_t>::max() &&
           std::in_range<kwk::config::size_type>(cosize);
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Checks that a view keeps the block levels of its source's region

    `check_collection_init` calls the function with the shape, the stride, and the offset of the
    collection it checks. The function checks the `keeps_levels` condition at the region slot
    where the view starts.

    The view's axes that are shorter than a block stay in the block the view starts in, and the
    others step by whole blocks. A `KIWAKU_ASSUME` checks this condition for a view of a
    memory-backed source whose region is not [linear](@ref kwk_dev_base_space_region).

    @tparam OwnsRegion whether the built collection owns its region.
    @param col the source collection.
    @param shp the shape of the view.
    @param stride the stride of the view.
    @param off the offset of the view, in slots after the first slot of the source.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp check_window
  **/
  //====================================================================================================================
  template<collection_like Col, bool OwnsRegion, typename Shp, typename Stride>
  constexpr void
  check_window(Col const& col, Shp const& shp, Stride const& stride, kwk::config::position_type off)
  {
    if constexpr(!OwnsRegion && !kwk::__::collection_function_backed_v<Col> &&
                 !kwk::__::linear_region_v<Col>)
      KIWAKU_ASSUME(
          kwk::__::keeps_levels(col->region().levels(), shp, stride, first_slot(col) + off),
          "[KIWAKU] - a view over a blocked (AoSoA / tiled) source must keep the source's block "
          "structure : an axis of the view runs from one block to the next");
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Accepts, without a check, a finder of a type other than `lookup`

    `make_collection` calls `check_finder` on the finder of the bag. The other overload reads the
    number of keys and the fallback of a `lookup`. Other finder classes need not define these
    members, so this overload has an empty body.

    @tparam Finder the type of the finder.
    @tparam Shp the collection's shape type.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp check_finder
  **/
  //====================================================================================================================
  template<typename Finder, kwk::concepts::shape Shp>
  constexpr void check_finder(Finder const&, Shp const&)
  {
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Checks that a `lookup` finder resolves every key, and its fallback, to an element

    `make_collection` calls the function on the finder of the bag, with the shape of the
    collection. A `lookup` resolves a key to its rank among the keys, or to the fallback, and the
    collection reads the element at that slot.

    The finder has at most as many keys as the collection has elements, and its fallback is less
    than that number of elements, unless the collection is empty. A finder with more keys than a
    static shape has elements does not compile, and a `KIWAKU_ASSUME` checks the other cases.

    @param finder the finder.
    @param shp the shape of the collection.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp check_finder_lookup
  **/
  //====================================================================================================================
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

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Checks the options of a collection built over another collection

    The builder's call operator calls the function on the result of `collection_transform`,
    before it builds any component of the collection.

    The user options are checked for their [compatibility](@ref kwk_dev_builder_view) with the
    source. The shape, the stride, and the offset of the built collection are checked for their
    [fit](@ref kwk_dev_builder_view_fit) in the region of the source, whose length is the
    [cosize](@ref kwk_dev_layout_measures) of its layout. A table over a collection is valid only
    when the source has its canonical stride. The option types are checked by a `static_assert`,
    and the option values by a `KIWAKU_ASSUME`.

    @param col the source collection.
    @param user the user options, without the source.
    @param bag the merged options, after `collection_transform`.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp check_collection_init
  **/
  //====================================================================================================================
  template<collection_like Col, typename User, typename Bag>
  constexpr void check_collection_init(Col const& col, User const& user, Bag const& bag)
  {
    using element_type         = source_components<Col>::element_type;
    using shape_type           = source_components<Col>::shape_type;
    using order_type           = source_components<Col>::order_type;
    using accessor_type        = source_components<Col>::accessor_type;
    constexpr bool is_product  = kumi::concepts::product_type<element_type>;
    constexpr bool rebase      = decltype(get<kwk::offset>(std::declval<Bag const&>()))::has_value;
    constexpr bool owns_region = owns_region_of<Bag>;
    auto const     off         = rebase_offset_of(bag);

    constexpr bool disallowed_slot =
        decltype(get<kwk::boundary>(std::declval<User const&>()))::has_value ||
        decltype(get<kwk::traversal>(std::declval<User const&>()))::has_value ||
        decltype(get<kwk::continuous>(std::declval<User const&>()))::has_value ||
        decltype(get<kwk::base_index>(std::declval<User const&>()))::has_value ||
        decltype(get<kwk::callable>(std::declval<User const&>()))::has_value ||
        decltype(get<kwk::finder>(std::declval<User const&>()))::has_value;
    static_assert(!disallowed_slot,
                  "[KIWAKU] - this option is not allowed over a collection source : the collection "
                  "carries its own addressing (the whole pipeline is the unit of replacement)");

    static_assert(!(rebase && accessor_type::parametric_sink),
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

    if constexpr(decltype(get<kwk::kind>(std::declval<User const&>()))::has_value)
    {
      using user_kind_t = std::remove_cvref_t<decltype(get<kwk::kind>(user).value)>::element_type;
      static_assert(std::is_same_v<user_kind_t, element_type>,
                    "[KIWAKU] - the collection source's kind is fixed : kwk::as<...> over a "
                    "collection must name the source's element type");
    }

    if constexpr(decltype(get<kwk::storage_order>(std::declval<User const&>()))::has_value)
    {
      using user_order_t = std::remove_cvref_t<decltype(get<kwk::storage_order>(user).value)>;
      static_assert(
          std::is_same_v<user_order_t, order_type>,
          "[KIWAKU] - the collection source's storage order is fixed : a view / table over "
          "a collection borrows the source's order");
    }

    if constexpr(decltype(get<kwk::of_shape>(std::declval<User const&>()))::has_value &&
                 !decltype(get<kwk::of_stride>(std::declval<User const&>()))::has_value)
    {
      using user_shp_t         = std::remove_cvref_t<decltype(get<kwk::of_shape>(user).value)>;
      using flat_shape_t       = decltype(kumi::flatten_all(std::declval<shape_type const&>()));
      constexpr bool flat_base = kumi::size_v<shape_type> == kumi::size_v<flat_shape_t>;
      static_assert(std::is_same_v<user_shp_t, shape_type> ||
                        (flat_base && !accessor_type::parametric_sink),
                    "[KIWAKU] - a reshape over a collection source needs a flat base (no tiles, no "
                    "per-field fibers)");
    }

    auto const non_canonical = col->stride() != kwk::to_stride(col->shape(), col->order());

    if constexpr(owns_region)
      KIWAKU_ASSUME(!non_canonical,
                    "[KIWAKU] - a table over a collection source requires the source laid out in "
                    "its canonical stride");

    if constexpr(!owns_region &&
                 !decltype(get<kwk::of_stride>(std::declval<User const&>()))::has_value)
    {
      using merged_shp_t =
          std::remove_cvref_t<decltype(get<kwk::of_shape>(std::declval<Bag const&>()).value)>;
      constexpr bool reshaped = !std::is_same_v<merged_shp_t, shape_type>;
      KIWAKU_ASSUME(
          !((reshaped || (!is_product && off != 0)) && non_canonical),
          "[KIWAKU] - a re-shape or an offset over a strided (non-canonical) source is refused : "
          "the canonical walk would cross the source's gaps, slice the source instead");
    }

    auto const source_flat = static_cast<std::size_t>(col->layout().cosize());
    KIWAKU_ASSUME(off <= source_flat,
                  "[KIWAKU] - the offset runs past the source collection's region");
    auto const available_count = source_flat - off;

    auto const shp             = get<kwk::of_shape>(bag).value;
    auto const order           = get<kwk::storage_order>(bag).value_or(kwk::order::row_major);
    auto const stride          = get<kwk::of_stride>(bag).value_or(kwk::to_stride(shp, order));
    auto const span            = static_cast<std::size_t>(stride.cosize(shp));

    check_window<Col, owns_region>(col, shp, stride, off);

    if constexpr(!rebase && is_product)
      KIWAKU_ASSUME(shp.size() == col->shape().size(),
                    "[KIWAKU] - a product view / table keeps the source collection's record count");
    auto const required = owns_region ? static_cast<kwk::config::position_type>(shp.size()) : span;
    KIWAKU_ASSUME(required <= available_count,
                  "[KIWAKU] - the region does not fit the source collection's region");
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Checks that a table read along a curve can be filled from its source

    `layout_part` calls the function with the accessor of the collection.

    A sink that follows a space-filling curve takes the index it computes as the slot of the
    region, so it reads a table correctly only when the region is a flat copy of the source, in
    the order of the canonical walk. For a table with such a sink, filled from a source or from a
    collection's callable, a `static_assert` refuses a record kind, and a `KIWAKU_ASSUME` refuses
    a stride other than the canonical stride.

    @tparam Element the collection kind.
    @tparam Bag the type of the bag.
    @param shp the shape.
    @param stride the stride.
    @param order the storage order.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp parametric_check
  **/
  //====================================================================================================================
  template<typename Element,
           typename Bag,
           typename Accessor,
           typename Shp,
           typename Stride,
           typename Order>
  constexpr void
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
      KIWAKU_ASSUME(stride == canon,
                    "[KIWAKU] - a parametric table cannot be populated over a free embedding : the "
                    "fill scatters the source to the strided slots, the read is curve-ordered");
    }
  }
}
