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
#include <kiwaku/container/cells.hpp>
#include <kiwaku/utility/layout.hpp>
#include <kiwaku/detail/product_type.hpp>
#include <kiwaku/detail/type_traits.hpp>
#include <kiwaku/container/collection.hpp>
#include <kiwaku/settings/options.hpp>
#include <kiwaku/settings/kind.hpp>
#include <kiwaku/settings/source.hpp>
#include <kiwaku/settings/source/collection_source.hpp>
#include <kiwaku/settings/allocator.hpp>
#include <kiwaku/settings/callable.hpp>
#include <kiwaku/settings/layout.hpp>

#include <cstddef>
#include <cstring>
#include <type_traits>
#include <utility>

namespace kwk::__
{
  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Removes the leading field axis from the shape of an initializer list of records

    For a record kind, an initializer list given to `kwk::table` has an inner list per field, so
    its shape starts with the number of fields. The remaining extents are the table's shape.
    In `fold_shape`, this function object gives that shape when the call has no shape option, and
    the number of records to compare with the shape option otherwise.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp drop_field_axis
  **/
  //====================================================================================================================
  inline constexpr auto drop_field_axis = [](auto const& as_written)
  { return kwk::as_shape(kumi::pop_front(as_written.self())); };

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Checks whether a bag builds a table over a collection

    The trait is `true` for a bag that owns its region and has the option `kwk::__::accessor`,
    which `kwk::collection::options()` adds. The table built from such a bag fills a new region
    from the elements of its source collection, or from the callable of a function-backed source.

    @tparam Bag the bag type.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp collection_table_of
  **/
  //====================================================================================================================
  template<typename Bag>
  inline constexpr bool collection_table_of =
      owns_region_of<Bag> && decltype(get<accessor>(std::declval<Bag const&>()))::has_value;

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Checks whether a bag builds a collection that calls a function for each element

    The trait is `true` for a bag with `kwk::callable`, unless `collection_table_of` is `true` for
    the bag. `storage_part` gives such a collection no storage, and `generator_part` gives it the
    callable.

    @tparam Bag the bag type.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp function_backed_of
  **/
  //====================================================================================================================
  template<typename Bag>
  inline constexpr bool function_backed_of =
      decltype(get<kwk::callable>(std::declval<Bag const&>()))::has_value &&
      !collection_table_of<Bag>;

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Derives the source option of a view that starts at an offset of a scalar collection

    `collection_transform` calls the function, and the option it returns replaces the source or
    the callable that the merged options inherit from the collection. A view at an
    [offset](@ref kwk_dev_builder_view_offset) then reads the same memory, or calls the same
    callable, from a later slot.

    A function-backed source gives an `offset_callable` over its callable. A memory-backed source
    gives a `pointer_option` over the bytes of its storage. This pointer starts `off` times the
    size of the kind after the first byte. The view keeps the source's kind, which the merged
    options name. The result is empty without an offset and for a source of records.

    @tparam Rebase whether the options name an offset.
    @param col the source collection.
    @param off the offset, in [slots](@ref kwk_dev_collection_members) after the source's first
           element.
    @return a tuple of the option, or an empty tuple.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp rebased_value_source
  **/
  //====================================================================================================================
  template<bool Rebase, typename ColRef>
    requires kwk::__::collection_like<std::remove_cvref_t<ColRef>>
  [[nodiscard]] constexpr auto rebased_value_source(ColRef&& col, kwk::config::position_type off)
  {
    using Col          = std::remove_cvref_t<ColRef>;
    using element_type = source_components<Col>::element_type;

    if constexpr(!Rebase || kumi::concepts::product_type<element_type>) return kumi::tuple<> {};
    else if constexpr(kwk::__::collection_function_backed_v<Col>)
      return kumi::tuple {
          kwk::callable = __::offset_callable<std::remove_cvref_t<decltype(col->generator())>> {
                                                                                                col->generator(), off}
      };
    else
    {
      auto const shift = static_cast<std::size_t>(off) * sizeof(element_type);
      return kumi::tuple {kwk::__::pointer_option {col->storage().data() + shift}};
    }
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Derives the `of_region` and `placed` options of a view over a collection

    `collection_transform` calls the function, and `region_part` and `placement_part` read the
    two options when the view is assembled. A view over a collection of records therefore has the
    [block levels](@ref kwk_dev_base_space_views) of the table that owns its memory, whatever its
    own shape and stride.

    `of_region` names the source's `region_t`. `placed` names the source's placement, unless
    the options already name one. A table takes neither, and a view takes only the components
    its source has.

    @tparam OwnsRegion whether the built collection owns its region.
    @tparam Merged the type of the source's options merged with the user's options.
    @param col the source collection.
    @return a tuple of the options the view takes.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp carried_space
  **/
  //====================================================================================================================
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

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Replaces, in the merged options, the components a view derives from its source

    The builder's call operator calls the function for a bag whose source is a collection, after
    it merges the source's options with the user's options and before it calls
    `check_collection_init`.

    The results of `rebased_value_source`, `rebased_product_bundle`, and `carried_space` replace
    the options with the same identifiers, and the other options are kept. The stride option is
    removed when the user names a shape of a type other than the source's shape type, without a
    stride, and the view then has the [canonical stride](@ref kwk_dev_extents_order) of its shape.
    The shapes are compared by their types, so a new shape of the same type as the source's shape
    keeps the source's stride, whatever its extents.

    @tparam User the type of the user's options.
    @param col the source collection. A `const` source gives the view a pointer to `const`.
    @param merged the source's options merged with the user's options.
    @return the options the collection is built from.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp collection_transform
  **/
  //====================================================================================================================
  template<typename ColRef, typename User, typename Merged>
    requires kwk::__::collection_like<std::remove_cvref_t<ColRef>>
  [[nodiscard]] constexpr auto collection_transform(ColRef&& col, User const&, Merged const& merged)
  {
    using Col                  = std::remove_cvref_t<ColRef>;
    using shape_type           = source_components<Col>::shape_type;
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

    constexpr bool stride_drop =
        decltype(get<kwk::of_shape>(std::declval<User const&>()))::has_value &&
        !decltype(get<kwk::of_stride>(std::declval<User const&>()))::has_value &&
        !std::is_same_v<merged_shp_t, shape_type>;
    if constexpr(stride_drop) return strip_fields<stride_id>(out);
    else return out;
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

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Returns a `kumi::tuple` of references to the leaves of a value, in depth-first order

    `field_leafs_of` calls the function on each value that its fetcher returns.

    @param v the value.
    @return the result of `leaf_refs_of` for a record, and a tuple of one reference to the value
            for a scalar.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp flat_leaf_refs_of
  **/
  //====================================================================================================================
  template<typename V> constexpr auto flat_leaf_refs_of(V const& v)
  {
    using V0 = std::remove_cvref_t<V>;
    if constexpr(kumi::concepts::product_type<V0>) return kwk::__::leaf_refs_of<V0>(v);
    else return kumi::tuple<std::add_lvalue_reference_t<V0 const>> {v};
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Concatenates the leaf references of the values that a fetcher returns for the indices 0
           to `N - 1`

    `populate_region` calls the function with a fetcher that returns the field `I` or the leaf
    `I` of a source element, and makes a record from the result with `build_nested`. A
    `static_assert` requires the fetcher to return a reference, since the leaf references of a
    returned value would bind a destroyed temporary.

    @tparam N the number of values.
    @param field_at the fetcher, called as `field_at.template operator()<I>()`.
    @return the tuple of the leaf references, in index order.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp field_leafs_of
  **/
  //====================================================================================================================
  template<std::size_t N, typename FieldAt> constexpr auto field_leafs_of(FieldAt const& field_at)
  {
    return [ & ]<std::size_t... I>(std::index_sequence<I...>)
    {
      static_assert((std::is_reference_v<decltype(field_at.template operator()<I>())> && ...),
                    "[KIWAKU] - the fetcher of field_leafs_of must return a reference: the leaf "
                    "references of a returned value would dangle");
      return kumi::cat(flat_leaf_refs_of(field_at.template operator()<I>())...);
    }(std::make_index_sequence<N> {});
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Constructs the elements of a table from the elements of a source, one by one

    `populate_region` calls the function for a table that one `std::memcpy` does not
    [fill](@ref kwk_dev_builder_fill).

    `canon` is the table's stride. For a table with a finder, `canon` is the
    [canonical stride](@ref kwk_dev_extents_order) of the table's shape, because the elements of
    such a table are at the slots 0 to `size() - 1`.

    The element at a position is read from `face` at that position, and constructed at the slot
    that `canon` gives to the position. The slot is written through the table's topology, and
    the table's accessor is not called.

    @param coll the table, whose elements are not constructed yet or have trivially destructible
           leaves.
    @param face the source, read as `face[i...]` with the coordinates of an element.
    @param canon the stride that gives the slot of a position in the table.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp flat_fill
  **/
  //====================================================================================================================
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

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Returns the type of a source's single pointer, as a `std::type_identity`

    The type is `void` for a source without a `source_pointer` overload, such as `il_option`, and
    for a source with a pointer per field. `il_option` is the source option of an initializer
    list.

    The alias `raw_pointer_t<Src>` is the type inside the `std::type_identity`.
    `populate_region` compares this alias with `void`. A single `std::memcpy` fills the table
    from that pointer when:
      - the type is not `void`.
      - the kind is a trivially copyable scalar.
      - the table has a finder, or a static canonical stride.

    @tparam Src the source type.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp raw_pointer_of
  **/
  //====================================================================================================================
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

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Reads the callable of a function-backed collection from its bag, as a tuple that is
           empty for any other collection

    `make_collection` calls the function and puts its result in the component pack, after
    the finder. The callable is the `kwk::callable` option of a bag for which `function_backed_of`
    is `true`.

    @param bag the bag.
    @return a tuple of the callable option, or an empty tuple.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp generator_part
  **/
  //====================================================================================================================
  template<typename Bag> constexpr auto generator_part(Bag const& bag)
  {
    constexpr bool function_backed = function_backed_of<Bag>;
    if constexpr(function_backed) return kumi::tuple {get<kwk::callable>(bag).value};
    else return kumi::tuple<> {};
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Constructs the elements of a new table from its bag

    The collection constructor that takes a `populate_t` calls this function, through the
    callback that `make_collection` passes to it. The elements depend on the bag:
      - for a function-backed bag, the function constructs nothing.
      - for a bag without a source or a callable, the function calls `default_construct_cells`.
      - for a table over a collection with a callable, the table stores at each slot the value
        that the callable returns for the slot.
      - for a bag with a source, the table stores at each position the source element of the
        same rank in the [canonical walk](@ref kwk_dev_builder_fill), after skipping
        `kwk::offset` elements of a collection source. Instead, a nested initializer list gives its
        element at that position, and so do an array of arrays and each nested field list of a
        list of records.

    One `std::memcpy` copies every element when three conditions hold:
      - the kind is a trivially copyable scalar.
      - `raw_pointer_of` finds a single pointer in the source.
      - the table has a finder, or a static and canonical stride.

    Otherwise `flat_fill` constructs each element. For a fully static stride, the choice between
    the canonical and the strided walk is made at compile time, and only the chosen walk is
    instantiated.

    @tparam Element the collection kind.
    @tparam Shapetype the shape type.
    @tparam Stridetype the stride type.
    @tparam Ordert the storage order type.
    @param bag the bag.
    @param shp the shape.
    @param stride the stride.
    @param order the storage order.
    @param coll the table, whose elements are not constructed yet or have trivially
           destructible leaves.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp populate_region
  **/
  //====================================================================================================================
  template<typename Element,
           typename Shapetype,
           typename Stridetype,
           typename Ordert,
           typename Bag,
           typename Shp,
           typename Stride,
           typename Order,
           typename Coll>
  constexpr void populate_region(Bag const&    bag,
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
        constexpr bool gen_fill = collection_table_of<Bag> && decltype(gen_opt)::has_value;
        if constexpr(gen_fill)
        {
          auto&      gen    = gen_opt.value.generator();
          auto const reader = [ &gen, stride ](auto const& pos)
          {
            auto const slot = __::positioned_dot(pos, stride);
            return gen(static_cast<kwk::config::position_type>(slot));
          };
          populate_flat(coll, face_of(reader));
        }
        else if constexpr(!std::is_same_v<src_t, void>)
        {
          static_assert(!gen_opt.has_value,
                        "[KIWAKU] - a table has one value source: kwk::source and kwk::callable "
                        "cannot be given together");
          constexpr bool nested_array = nested_array_source_v<std::remove_cvref_t<src_t>>;
          auto const     c_stride     = kwk::to_stride(shp, kwk::order::row_major);
          auto const     src_stride   = [ & ]
          {
            if constexpr(nested_array) return c_stride;
            else return canon;
          }();
          auto const make_face = [ & ]()
          {
            using S = std::remove_cvref_t<src_t>;
            if constexpr(is_initializer_list_source_v<S>)
            {
              auto const list = src.value.list_;
              if constexpr(kumi::concepts::product_type<element_e>)
              {
                using field_list_t = typename std::decay_t<decltype(list)>::value_type;
                auto const reader  = [ list, canon ](auto const& pos)
                {
                  constexpr auto rank        = kumi::size_v<std::remove_cvref_t<decltype(pos)>>;
                  constexpr bool by_position = il_rank_v<field_list_t> == rank;
                  static_assert(by_position || il_rank_v<field_list_t> == 1,
                                "[KIWAKU] - each field of a list of records is a flat list or has "
                                "one level per extent of the shape");
                  return kwk::__::build_nested<element_e, 0>(
                      field_leafs_of<kumi::size_v<element_e>>(
                          [ & ]<std::size_t I>() -> decltype(auto)
                          {
                            if constexpr(by_position) return il_at(list.begin()[ I ], pos);
                            else return list.begin()[ I ].begin()[ __::positioned_dot(pos, canon) ];
                          }));
                };
                return face_of(reader);
              }
              else
              {
                auto const reader = [ list ](auto const& pos)
                {
                  static_assert(il_rank_v<std::decay_t<decltype(list)>> <=
                                    kumi::size_v<std::remove_cvref_t<decltype(pos)>>,
                                "[KIWAKU] - an initializer list has at most one level per extent "
                                "of the shape");
                  return il_at(list, pos);
                };
                return face_of(reader);
              }
            }
            else if constexpr(is_collection_source_option<S>)
            {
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
              auto const sp = source_pointer(src.value);
              if constexpr(kumi::concepts::product_type<std::remove_cvref_t<decltype(sp)>>)
              {
                auto const lsrc   = kumi::flatten_all(sp);
                auto const reader = [ lsrc, src_stride ](auto const& pos)
                {
                  auto const r = __::positioned_dot(pos, src_stride);
                  return kwk::__::build_nested<element_e, 0>(
                      field_leafs_of<leaf_count_v<element_e>>(
                          [ & ]<std::size_t I>() -> decltype(auto)
                          { return kumi::get<I>(lsrc)[ r ]; }));
                };
                return face_of(reader);
              }
              else if constexpr(kumi::concepts::product_type<element_e>)
              {
                auto const reader = [ sp, src_stride ](auto const& pos)
                {
                  auto const  r    = __::positioned_dot(pos, src_stride);
                  auto const* recs = reinterpret_cast<std::remove_const_t<element_e> const*>(sp);
                  return recs[ r ];
                };
                return face_of(reader);
              }
              else
              {
                auto const reader = [ sp, src_stride ](auto const& pos)
                {
                  auto const  r = __::positioned_dot(pos, src_stride);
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
          constexpr bool fast =
              !is_product && !std::is_same_v<__::raw_pointer_t<src_t>, void> &&
              std::is_trivially_copyable_v<std::remove_const_t<element_e>> &&
              (!nested_array || std::is_same_v<decltype(canon), decltype(c_stride)>);
          auto const raw_copy = [ & ](auto const* sp)
          {
            std::memcpy(coll->storage().data(),
                        sp,
                        static_cast<std::size_t>(shp.size()) *
                            sizeof(std::remove_const_t<element_e>));
          };
          if constexpr(associative)
          {
            if constexpr(fast)
            {
              raw_copy(source_pointer(src.value));
            }
            else
            {
              flat_fill(coll, make_face(), canon);
            }
          }
          else if constexpr(fast)
          {
            if constexpr(static_canonical) raw_copy(source_pointer(src.value));
            else populate_flat(coll, make_face());
          }
          else
          {
            populate_flat(coll, make_face());
          }
        }
        else __::default_construct_cells(coll);
      }
    }
  }
}
