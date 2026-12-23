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
#include <kiwaku/container/builder/checks.hpp>
#include <kiwaku/container/builder/storage.hpp>
#include <kiwaku/container/builder/accessor.hpp>
#include <kiwaku/container/cells.hpp>
#include <kiwaku/memory/algorithms/copy.hpp>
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

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace kwk
{
  namespace __
  {
    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief The class of `kwk::builder`, the function object that builds a collection from a bag

      The class is empty, and each of its members, the call operator included, is a static function
      that performs one step of the [construction](@ref kwk_dev_builder_steps). Among these
      members, `make_collection` calls free functions of `kwk::__` to build most of the
      collection's components.

      `kwk::table`, `kwk::view`, and `kwk::generator` gather their arguments in a bag and call
      `kwk::builder` on it. The slices, the partial indices, and `kwk::get` of a collection do the
      same with a bag that names the collection as its source.

      ## Example:
      @snippet{trimleft} doc/developer/builder_internals.cpp builder_t
    **/
    //==================================================================================================================
    struct builder_t
    {
      //================================================================================================================
      /**
        @ingroup kiwaku_developer_builder
        @brief Builds a collection from a bag

        The function merges the options of the bag over the
        [base bag](@ref kwk_dev_builder_sources) of its source with `kwk::right_merge`, so an
        option of the call replaces the option of the source with the same identifier. A bag whose
        source is a collection then passes through `collection_transform` and
        `check_collection_init`, and a bag without a source is used as it is. `make_collection`
        assembles the collection from the merged bag and from four values that `derive_layout`
        computes from it:
          - the kind.
          - the shape.
          - the stride.
          - the storage order.

        Only a bag that contains a source or a callable, or that owns its region, satisfies the
        constraint of the operator. A source that is a temporary owning its elements satisfies it
        only in a bag that owns its region. With a source that is not a collection, a
        `static_assert` fails for `kwk::offset`, and another for `kwk::callable`.

        The operator takes the source's collection through the reference that the source returns,
        without an added `const`, so a view over a mutable collection is writable.

        @param bag the bag.
        @return the collection.

        ## Example:
        @snippet{trimleft} doc/developer/builder_internals.cpp builder_call
      **/
      //================================================================================================================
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
            static_assert(!rebase,
                          "[KIWAKU] - kwk::offset needs a collection source to anchor against");
            static_assert(!decltype(get<kwk::callable>(std::declval<Bag const&>()))::has_value,
                          "[KIWAKU] - a collection has one value source: kwk::source and "
                          "kwk::callable cannot be given together");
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
          return kumi::apply([ & ](auto&&... slots)
                             { return make_collection(bag, KIWAKU_FWD(slots)...); },
                             derive_layout(bag));
        }
      }

      //================================================================================================================
      /**
        @ingroup kiwaku_developer_builder
        @brief Returns the kind option of a collection from its bag

        `derive_layout` calls the function. The kind is the `kwk::kind` option of the bag. Without
        it, the kind is the `value_type` of the `kwk::callable` option, and `kwk::real64` without
        either.

        @param bag the bag.
        @return the kind, a `kind_option`.

        ## Example:
        @snippet{trimleft} doc/developer/builder_internals.cpp fold_kind
      **/
      //================================================================================================================
      template<typename Bag> static constexpr auto fold_kind(Bag const& bag)
      {
        auto const gen_opt  = get<kwk::callable>(bag);
        auto const gen_kind = gen_opt.transform(
            [ & ](auto const& g)
            { return kwk::as<typename std::remove_cvref_t<decltype(g)>::value_type>(); });
        return get<kwk::kind>(bag).value_or(gen_kind.value_or(kwk::real64));
      }

      //================================================================================================================
      /**
        @ingroup kiwaku_developer_builder
        @brief Returns the shape of a collection from its bag

        `derive_layout` calls the function with the bag and the kind that `fold_kind` returns. The
        shape is the `kwk::of_shape` option of the bag. Without it, an initializer list given as
        source gives the shape of its nesting. For a record kind, `drop_field_axis` removes the
        field axis from this shape. Any other bag gives a shape of one extent `kwk::_`,
        which is 0 when no option sets it, so a generator built without a shape has no element.

        For an initializer list, a `KIWAKU_ASSUME` checks that a list of records has one inner list
        per field. With a `kwk::of_shape` option, another checks that a list of scalars has that
        shape, and that a list of records has as many records as that shape has elements.

        @param bag the bag.
        @return the shape.

        ## Example:
        @snippet{trimleft} doc/developer/builder_internals.cpp fold_shape
      **/
      //================================================================================================================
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
              else return kwk::__::shape_t {kwk::_};
            });
        auto const gen_shape =
            gen_opt.transform([](auto const& g) { return kwk::__::shape_of(g); });

        auto shp = explicit_shp.value_or(
            src_shape.value_or(gen_shape.value_or(kwk::__::shape_t {kwk::_})));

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

      //================================================================================================================
      /**
        @ingroup kiwaku_developer_builder
        @brief Returns the stride of a collection from its bag, and checks the stride and the size
               of the source

        `derive_layout` calls this function, which returns the `kwk::of_stride` option of the bag,
        or else the [canonical stride](@ref kwk_dev_extents_order) of the shape in its storage
        order. Its `static_assert` requires one step per flat extent.

        An explicit stride must also pass the [checks](@ref kwk_dev_builder_checks) on negative
        steps and on a [cosize](@ref kwk_dev_layout_measures) outside `kwk::config::size_type`,
        which run at compile time when their values are static. The cosize check takes the cosize
        of an empty shape as 0 when the bag has `kwk::offset`, since a slice of a collection can be
        empty under any stride. Without `kwk::offset`, the check fails for an empty shape whose
        cosize is negative.

        When the explicit stride is not canonical, a `KIWAKU_ASSUME` fails if two positions share
        one slot. The function finds such positions by marking every slot in a buffer from
        `std::malloc`, and `KIWAKU_ASSERT` reports a failed allocation even if `NDEBUG` is defined.

        The size of a source is given by a member `size()` or a static member `size`. When the
        source has a size, a table may not exceed that many elements, nor may the cosize of a view.
        For a view of records, the region size that `kwk::region_bytes` computes may not exceed the
        size in bytes of that many records.

        @param bag the bag.
        @param shp the shape that `fold_shape` returns.
        @param order the storage order.
        @return the stride.

        ## Example:
        @snippet{trimleft} doc/developer/builder_internals.cpp fold_stride
      **/
      //================================================================================================================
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

          auto const     canon = kwk::to_stride(shp, order);
          constexpr bool static_empty =
              kwk::concepts::fully_static<shp_t> && kwk::empty_domain(shp_t {});
          if constexpr(!static_empty)
          {
            if(stride != canon && wide > 0)
            {
              std::size_t const bytes = static_cast<std::size_t>(wide);
              char* const       seen  = static_cast<char*>(std::malloc(bytes));
              KIWAKU_ASSERT(
                  seen, "[KIWAKU] - the embedding's occupancy check could not allocate its buffer");
              std::memset(seen, 0, bytes);
              bool collision = false;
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

      //================================================================================================================
      /**
        @ingroup kiwaku_developer_builder
        @brief Computes the kind, shape, stride, and storage order of a collection from its options

        The call operator calls the function on the merged bag, and gives its four results to
        `make_collection`. `fold_kind`, `fold_shape`, and `fold_stride` compute the kind, the shape,
        and the stride. The storage order is the `kwk::storage_order` option of the bag, and
        `kwk::order::row_major` without it.

        @param bag the bag.
        @return a `kumi::tuple` of the kind, the shape, the stride, and the storage order.

        ## Example:
        @snippet{trimleft} doc/developer/builder_internals.cpp derive_layout
      **/
      //================================================================================================================
      template<typename Bag> static constexpr auto derive_layout(Bag const& bag)
      {
        auto const kind   = fold_kind(bag);
        auto const shp    = fold_shape(bag, kind);
        auto const order  = get<kwk::storage_order>(bag).value_or(kwk::order::row_major);
        auto const stride = fold_stride(bag, kind, shp, order);
        return kumi::tuple {kind, shp, stride, order};
      }

      //================================================================================================================
      /**
        @ingroup kiwaku_developer_builder
        @brief Assembles a collection from its bag and from the results of `derive_layout`

        The call operator returns this function's result.

        Five free functions of `kwk::__` give the collection's components, except the finder, the
        kind, and the storage order:
          - `layout_part`.
          - `storage_part`.
          - `region_part`.
          - `placement_part`.
          - `generator_part`.

        The finder is the bag's `kwk::finder` option, which the function passes to `check_finder`
        before the assembly. The function concatenates the components in the
        [pack order](@ref kwk_dev_builder_pack) and passes the result to `kwk::collection`, whose
        deduction guide decays each component. The storage is moved into the pack, since a heap
        blob cannot be copied.

        For a bag that owns its region, the table is built by the constructor that takes a
        `populate_t`. The function passes to the constructor a callback that calls
        `populate_region` on the new table. When an element constructor throws during this call,
        no destructor runs on the elements not yet constructed.

        @param bag the bag.
        @param kind the kind.
        @param shp the shape.
        @param stride the stride.
        @param order the storage order.
        @return the collection.

        ## Example:
        @snippet{trimleft} doc/developer/builder_internals.cpp make_collection
      **/
      //================================================================================================================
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

        auto layout      = __::layout_part<element_e, shapetype, order_t>(bag, shp, stride, order);
        auto storage     = __::storage_part<element_e, shapetype, stridetype, order_t>(
            bag, shp, stride, kumi::get<1>(layout));
        auto       base_space = __::region_part<element_e, order_t>(bag, shp, stride);
        auto       placement  = __::placement_part(bag);
        auto const finder     = get<kwk::finder>(bag).as_tuple();
        kumi::for_each([ & ](auto const& f) { check_finder(f, shp); }, finder);
        auto const gen      = __::generator_part(bag);
        auto       pack     = kumi::cat(KIWAKU_FWD(storage),
                                        KIWAKU_FWD(base_space),
                                        KIWAKU_FWD(layout),
                                        KIWAKU_FWD(placement),
                                        KIWAKU_FWD(finder),
                                        KIWAKU_FWD(gen),
                                        kumi::tuple {kind},
                                        kumi::tuple {order});
        auto const assemble = [](auto&&... c) { return kwk::collection {KIWAKU_FWD(c)...}; };

        if constexpr(owns_region_of<Bag>)
        {
          using coll_t        = decltype(kumi::apply(assemble, KIWAKU_FWD(pack)));
          auto const populate = [ & ](coll_t& coll)
          {
            __::populate_region<element_e, shapetype, stridetype, order_t>(
                bag, shp, stride, order, coll);
          };
          return kumi::apply([ & ](auto&&... c)
                             { return coll_t {__::populate_t {}, populate, KIWAKU_FWD(c)...}; },
                             KIWAKU_FWD(pack));
        }
        else return kumi::apply(assemble, KIWAKU_FWD(pack));
      }
    };
  }

  //====================================================================================================================
  /**
    @ingroup container
    @brief The function object that builds every **KIWAKU** collection

    A bag without an allocator whose source is a temporary owning range or collection does not
    compile.

    ## Example:
    @include doc/container.cpp
  **/
  //====================================================================================================================
  inline constexpr __::builder_t builder {};
}
