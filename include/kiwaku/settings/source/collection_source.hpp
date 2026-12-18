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
    template<kwk::__::collection_like C, bool Expiring = false> struct collection_source_option;

    //====================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief A view taken out of a temporary owning collection

      Its one use is the source of a table, as an rvalue : it has no element access, and an
      expiring view as the source of a view does not compile.
    **/
    //====================================================================================================================
    template<kwk::__::collection_like V> class expiring_view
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
      @brief The collection source : the held collection, a shallow by-pointer hold.

      Only own collections qualify — the holder needs the public accessors. `from` returns the
      option, not a bag : the collection's layout facts are not pre-bagged, the builder assembles
      them from the collection's public interface at build time (`kwk::collection::options`).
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
    //====================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief The source option that refers to a collection by a pointer

      The option stores a pointer to the collection and does not extend its lifetime. Whether the
      elements are writable depends on `C` alone: a `const` option over a `C` that is not `const`
      still gives a writable region.

      @tparam C the type of the collection.
      @tparam Expiring `true` for a temporary collection that owns its elements.
    **/
    //====================================================================================================================
    template<kwk::__::collection_like C, bool Expiring> struct collection_source_option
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

    //====================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief Whether a type is a source option that refers to a collection

      A source option of a memory region has the same identifier and no member `collection()`. A
      type without an identifier, such as a bag of options, gives `false`.
    **/
    //====================================================================================================================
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

    template<kwk::__::collection_like C>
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

    //! @ingroup kiwaku_developer_builder
    //! @brief Returns the type of the value of an optional source option, as a `type_value`,
    //!        `void` when the option is absent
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

    template<int Flags, typename Values>
    inline constexpr bool expiring_source_v<kwk::options<Flags, Values>> =
        expiring_source_v<source_slot_t<decltype(get<kwk::source>(
            std::declval<kwk::options<Flags, Values> const&>()))>>;

    // ── the carried order
    // ────────────────────────────────────────────────────────────────────────
    //
    // A collection stores the folded storage order as a pack member (derived once at
    // construction) : a view / table reads it off the held collection, never re-derived.

    //! @ingroup kiwaku_developer_builder
    //! @brief The types of the components that a view or a table reads from a collection source
    template<kwk::__::collection_like C> struct source_components
    {
      using kind_t   = std::remove_cvref_t<C>::value_type;
      using shape_t  = std::remove_cvref_t<decltype(std::declval<C const&>()->shape())>;
      using stride_t = std::remove_cvref_t<decltype(std::declval<C const&>()->stride())>;
      using order_t  = std::remove_cvref_t<decltype(std::declval<C const&>()->order())>;
      using axes_t   = std::remove_cvref_t<decltype(std::declval<C const&>()->axes())>;
      using topo_t   = std::remove_cvref_t<decltype(std::declval<C const&>()->topology())>;
      using acc_t    = std::remove_cvref_t<decltype(std::declval<C const&>()->accessor())>;
    };

    //! @ingroup kiwaku_developer_builder
    //! @brief Reads the offset option of a bag as a flat position, 0 without the option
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
