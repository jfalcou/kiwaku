//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/concepts/collection.hpp>
#include <kiwaku/detail/product_type.hpp>
#include <kiwaku/detail/type_traits.hpp>
#include <kiwaku/settings/layout.hpp>
#include <kiwaku/settings/options.hpp>
#include <kiwaku/settings/source/source_option.hpp>
#include <kiwaku/utility/topology/bundle.hpp>

#include <kumi/kumi.hpp>

#include <type_traits>
#include <utility>

namespace kwk
{
  namespace __
  {
    // Forward-declared : `config::preprocess_source` names it in a qualified template-id.
    template<collection_like C, bool Expiring = false> struct collection_source_option;

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief A view taken out of a temporary owning collection

      Its only use is as an rvalue source of a table. It has no element access, and an
      expiring view as the source of a view does not compile. A partial index, a slice, and
      `kwk::get<I>` return it in place of the view when the collection is
      [not borrowable](@ref kwk_dev_collection_ownership), since the elements of the view are
      destroyed with the collection at the end of the expression.

      @tparam V the type of the view.

      ## Example:
      @snippet{trimleft} doc/developer/options_internals.cpp expiring_view
    **/
    //==================================================================================================================
    template<collection_like V> class expiring_view
    {
    public:
      constexpr explicit expiring_view(V v) noexcept(std::is_nothrow_move_constructible_v<V>)
          : view_(std::move(v))
      {
      }

      expiring_view(expiring_view const&)            = delete;
      expiring_view& operator=(expiring_view const&) = delete;

    private:
      template<typename> friend struct kwk::config::preprocess_source;

      V view_;
    };
  }

  namespace config
  {
    //====================================================================================================================
    /**
      @brief The conversion of a collection given to `kwk::source`

      The specialization applies to **KIWAKU** collections alone. Its `from` returns a
      `collection_source_option` that stores a pointer to the collection, in place of a base bag.
      The builder reads the options from the collection's member `options()`.
    **/
    //====================================================================================================================
    template<typename T>
      requires(kwk::__::collection_like<std::remove_cvref_t<T>>)
    struct preprocess_source<T>
    {
      template<typename Col> static constexpr auto from(Col&& col)
      {
        return __::collection_source_option<std::remove_reference_t<Col>,
                                            !kwk::__::borrowable<Col>> {&col};
      }
    };

    // An expiring view is a source as an rvalue alone, so a named one cannot reach a table after
    // the collection it views has died.
    template<kwk::__::collection_like V> struct preprocess_source<__::expiring_view<V>>
    {
      static constexpr auto from(__::expiring_view<V>&& e) noexcept
      {
        return __::collection_source_option<V, true> {&e.view_};
      }
    };

    // Pass-through : an already-formed collection option is carried as-is.
    template<kwk::__::collection_like C, bool Expiring>
    struct preprocess_source<__::collection_source_option<C, Expiring>>
    {
      template<typename Opt> static constexpr auto from(Opt&& opt) { return KIWAKU_FWD(opt); }
    };
  }

  namespace __
  {
    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief The source option that refers to a collection by a pointer

      The option stores a pointer to the collection and does not extend its lifetime. Whether the
      elements are writable depends on `C` alone: a `const` option over a `C` that is not `const`
      still gives a writable region.

      For a collection `c`, it is the value of `kwk::source = c` and the source option of the bag
      that `c.options()` returns. The builder reads the collection through `collection()` and
      takes the base bag from its member `options()`. For a memory source `x`, the value of
      `kwk::source = x` is the [base bag](@ref kwk_dev_builder_sources) of the source. The source
      option of that bag stores the pointer, as `pointer_option` does for a pointer source.

      @tparam C the collection type.
      @tparam Expiring `true` for a temporary collection that owns its elements.

      ## Example:
      @snippet{trimleft} doc/developer/options_internals.cpp collection_source_option
    **/
    //==================================================================================================================
    template<collection_like C, bool Expiring> struct collection_source_option
    {
      using element_type    = C;
      using type            = collection_source_option<C, Expiring>;
      using identifier_type = source_id;
      using label_type      = __::label_constant<kwk::str {"Source"}>;

      static constexpr auto                    label() { return label_type::value; }

      template<typename Self> constexpr auto&& operator()(this Self&& self, identifier_type const&)
      {
        using fwd_t = __::copy_cvref_t<Self, collection_source_option>;
        return kwk::__::forward_like<Self>(static_cast<fwd_t&>(self));
      }

      constexpr C& collection() const noexcept { return *col_; }

      C*           col_;
    };

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief Tests whether a type is a source option that refers to a collection

      A source option of a memory region also has `source_id` as its identifier, and has no member
      `collection()`. A type without an identifier, such as a bag of options, gives `false`.

      The concept `is_collection_source_option` is defined as the result of the function. The
      concept `bag_holds_collection<Bag>` applies it to the value of `kwk::source` in a bag, and is
      true for a bag whose source is a collection. The builder tests `bag_holds_collection` to
      choose between the base bag of a memory source and the bag that the collection returns.

      @tparam T the type to test.
      @return `true` when `T` is such an option.

      ## Example:
      @snippet{trimleft} doc/developer/options_internals.cpp is_collection_source_option_of
    **/
    //==================================================================================================================
    template<typename T> constexpr bool is_collection_source_option_of()
    {
      using t_t = std::remove_cvref_t<T>;
      if constexpr(!requires { typename t_t::identifier_type; }) return false;
      else
      return std::is_same_v<typename t_t::identifier_type, source_id>&&
        requires(T const & t)
      {
        t.collection();
      };
    }
    template<typename T>
    concept is_collection_source_option = is_collection_source_option_of<T>();

    template<collection_like C>
    inline constexpr bool expiring_source_v<collection_source_option<C, true>> = true;

    // ── the one-step slot reads
    // ────────────────────────────────────────────────────────────────────────
    //
    // The source slot's payload is the held option (a collection source) or the family's base
    // bag (a `kwk::options`) : the held collection is one `element_type` away, there is no
    // descent.

    // An empty value carrier : a type travels a constexpr fold as a value, read back off its
    // `type`.
    template<typename T> struct type_value
    {
      using type = T;
    };

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief Returns an empty class that wraps the source option type of a lookup result, or that
             wraps `void` for an empty result

      `M` is the `maybe` type that the lookup of `kwk::source` in a bag returns. The result is a
      `type_value<T>`, which is an empty class whose member `type` is `T`. The alias
      `source_slot_t<M>` is that `T`.

      The alias gives the class of the source option from the bag type alone. Three entities read
      it and branch on that class:
        - the concept `bag_holds_collection`.
        - the specialization of `expiring_source_v` for a bag.
        - the builder function `populate_region`, which fills a table.

      @tparam M the type of the lookup result.
      @return an empty `type_value` whose member `type` is the type of the value.

      ## Example:
      @snippet{trimleft} doc/developer/options_internals.cpp slot_value_of
    **/
    //==================================================================================================================
    template<typename M> constexpr auto slot_value_of()
    {
      if constexpr(requires(M const& m) { m.value; })
        return type_value<std::remove_cvref_t<decltype(std::declval<M const&>().value)>> {};
      else return type_value<void> {};
    }
    template<typename M>
    using source_slot_t = typename std::remove_cvref_t<decltype(slot_value_of<M>())>::type;

    // The single routing fact of the construction : whether the bag's `source` slot holds a
    // collection source rather than a byte region.
    template<typename Bag>
    concept bag_holds_collection = is_collection_source_option<
        source_slot_t<decltype(get<kwk::source>(std::declval<Bag const&>()))>>;

    template<typename P>
    inline constexpr bool expiring_source_v<kumi::field<source_id, P>> = expiring_source_v<P>;

    template<typename Values>
    inline constexpr bool expiring_source_v<kwk::options<Values>> = expiring_source_v<
        source_slot_t<decltype(get<kwk::source>(std::declval<kwk::options<Values> const&>()))>>;

    // ── the carried order
    // ────────────────────────────────────────────────────────────────────────
    //
    // A collection stores the folded storage order as a pack member (derived once at
    // construction) : a view / table reads it off the held collection, never re-derived.

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief The types of the components that a view or a table reads from a collection source

      `element_type` is the element type of the collection. For a collection `c`, the other aliases
      are the types of its components, without reference or qualifier:
        - `shape_type`, `stride_type`, and `order_type`: the types of `c->shape()`, `c->stride()`,
          and `c->order()`.
        - `axes_type`, `topology_type`, and `accessor_type`: the types of `c->axes()`,
          `c->topology()`, and `c->accessor()`.

      The builder functions read the component types of a collection source from these aliases.
      `collection_transform` and `check_collection_init` compare them with the option types of the
      call.

      @tparam C the collection type.

      ## Example:
      @snippet{trimleft} doc/developer/options_internals.cpp source_components
    **/
    //==================================================================================================================
    template<collection_like C> struct source_components
    {
      using element_type  = std::remove_cvref_t<C>::value_type;
      using shape_type    = std::remove_cvref_t<decltype(std::declval<C const&>()->shape())>;
      using stride_type   = std::remove_cvref_t<decltype(std::declval<C const&>()->stride())>;
      using order_type    = std::remove_cvref_t<decltype(std::declval<C const&>()->order())>;
      using axes_type     = std::remove_cvref_t<decltype(std::declval<C const&>()->axes())>;
      using topology_type = std::remove_cvref_t<decltype(std::declval<C const&>()->topology())>;
      using accessor_type = std::remove_cvref_t<decltype(std::declval<C const&>()->accessor())>;
    };

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief Reads the offset option of a bag as a flat position, 0 without the option

      The [offset](@ref kwk_dev_builder_view_offset) is the slot of the source at which a view or
      a table over a collection starts. The builder reads it for three purposes:
        - to replace the pointer, the callable, or the [bundle](@ref kwk_dev_record_bundle) of
          the source by one that starts at the offset.
        - to check that the collection fits in the region of the source.
        - to fill a table from the elements after the offset.

      @param bag the bag.
      @return the offset, as a `kwk::config::position_type`.

      ## Example:
      @snippet{trimleft} doc/developer/options_internals.cpp rebase_offset_of
    **/
    //==================================================================================================================
    template<typename Bag> constexpr auto rebase_offset_of(Bag const& bag)
    {
      return static_cast<kwk::config::position_type>(
          get<kwk::offset>(bag).value_or(kwk::__::offset_option {0}));
    }
  } // namespace __

  //====================================================================================================================
  /**
    @brief The borrowed region of a collection source : the collection's own storage bytes.

    Not formed for a function-backed collection (no storage).
  **/
  //====================================================================================================================
  template<kwk::__::collection_like C, bool Expiring>
    requires(requires(C& c) { c->storage().data(); })
  constexpr auto source_pointer(__::collection_source_option<C, Expiring> const& src) noexcept
  {
    return src.collection()->storage().data();
  }
} // namespace kwk
