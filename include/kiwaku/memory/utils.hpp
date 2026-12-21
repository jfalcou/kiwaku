//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/detail/dependencies.hpp>
#include <kiwaku/concepts/collection.hpp>
#include <kiwaku/concepts/fully.hpp>
#include <kiwaku/detail/product_type.hpp>

#include <type_traits>
#include <utility>

namespace kwk::__
{
  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_storage
    @brief Is true for a kind that is not `const` and has no `const` leaf

    The trait is false for a `const` type. Its partial specialization for a
    [record](@ref kwk_dev_record) applies `mutable_leaves_trait` to the fields, which makes the
    trait false for a `const` [leaf](@ref kwk_dev_record_leaves) at any depth. `kwk::copy` and
    `kwk::fill` fail to compile for a collection of records with a leaf that cannot be assigned,
    since `writable_cells` tests the trait on a collection's kind.

    @tparam T the kind to test.

    ## Example:
    @snippet{trimleft} doc/developer/storage_internals.cpp mutable_leaves_v
  **/
  //====================================================================================================================
  template<typename T> inline constexpr bool mutable_leaves_v = !std::is_const_v<T>;

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_storage
    @brief The conjunction of `mutable_leaves_v` over a pack of types, as a `std::bool_constant`

    The partial specialization of `mutable_leaves_v` for a product type passes the alias to
    `kumi::apply_traits_t`, which instantiates it with the fields of the product type. Each field
    is tested by `mutable_leaves_v`, so a field that is a record is tested leaf by leaf.

    @tparam Ts the types to test.

    ## Example:
    @snippet{trimleft} doc/developer/storage_internals.cpp mutable_leaves_trait
  **/
  //====================================================================================================================
  template<typename... Ts>
  using mutable_leaves_trait = std::bool_constant<(mutable_leaves_v<Ts> && ...)>;

  template<kumi::concepts::product_type T>
  inline constexpr bool mutable_leaves_v<T> =
      !std::is_const_v<T> && kumi::apply_traits_t<mutable_leaves_trait, T>::value;

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_storage
    @brief Whether a collection's shape type is fully static

    `kwk::copy` compares the shapes of two such collections in a `static_assert`, and the shapes of
    any other pair at run time with `KIWAKU_ASSUME`. `kwk::copy` is `noexcept` when the trait holds
    for both collections and `nothrow_cell_copy_v` is true.

    @tparam C the collection type.

    ## Example:
    @snippet{trimleft} doc/developer/storage_internals.cpp static_shape_v
  **/
  //====================================================================================================================
  template<typename C>
  inline constexpr bool static_shape_v =
      kwk::concepts::fully_static<std::remove_cvref_t<decltype(std::declval<C&>()->shape())>>;

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_storage
    @brief The type `kwk::config::position_type`, whatever its index argument

    `kwk::copy` and `kwk::fill` convert each coordinate of an element to
    `kwk::config::position_type` before they pass it to `operator[]`. The unevaluated operands of
    `nothrow_cell_write_v` and `nothrow_cell_copy_v` contain that call, with an argument of type
    `cell_position_t<I>` for each index `I` of `cell_sequence_t`. Since the alias does not depend
    on `I`, the call takes a `kwk::config::position_type` for each flat axis.

    ## Example:
    @snippet{trimleft} doc/developer/storage_internals.cpp cell_position_t
  **/
  //====================================================================================================================
  template<std::size_t> using cell_position_t = kwk::config::position_type;

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_storage
    @brief Index sequence of a collection's flat axes

    The sequence has one index per extent of the flattened shape, so it has an index for each inner
    extent of a nested shape.

    @tparam C the collection type.

    ## Example:
    @snippet{trimleft} doc/developer/storage_internals.cpp cell_sequence_t
  **/
  //====================================================================================================================
  template<typename C>
  using cell_sequence_t = std::make_index_sequence<
      kumi::size_v<decltype(kumi::flatten_all(std::declval<C&>()->shape()))>>;

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_storage
    @brief Whether the assignment of a `V` to an element of a collection is `noexcept`

    The trait is the `noexcept` of the expression `c[p...] = v`, where `p...` is one position per
    flat axis. The trait is also the `noexcept` specification of `kwk::fill`.

    @tparam C the collection type.
    @tparam V the type of the value.

    ## Example:
    @snippet{trimleft} doc/developer/storage_internals.cpp nothrow_cell_write_v
  **/
  //====================================================================================================================
  template<typename C, typename V>
  inline constexpr bool nothrow_cell_write_v = []<std::size_t... I>(std::index_sequence<I...>)
  {
    return noexcept(std::declval<C&>()[ std::declval<cell_position_t<I>>()... ] =
                        std::declval<V const&>());
  }(cell_sequence_t<C> {});

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_storage
    @brief Whether assigning each leaf of an `In` element to the matching leaf of an `Out` element
           is `noexcept`

    `leaf_refs_of` turns an element of a [record](@ref kwk_dev_record) collection into a tuple of
    references to its [leaves](@ref kwk_dev_record_leaves), and `kwk::copy` assigns these
    references one by one. For a collection of records, `nothrow_cell_copy_v` is defined from this
    trait.

    @tparam Out the type of the collection that is written.
    @tparam In the type of the collection that is read.
    @tparam OutCell the element type of `Out`.
    @tparam InCell the element type of `In`.

    ## Example:
    @snippet{trimleft} doc/developer/storage_internals.cpp nothrow_leaf_assign_v
  **/
  //====================================================================================================================
  template<typename Out, typename In, typename OutCell, typename InCell>
  inline constexpr bool nothrow_leaf_assign_v = []<std::size_t... J>(std::index_sequence<J...>)
  {
    using out_refs = decltype(leaf_refs_of<typename Out::value_type>(std::declval<OutCell>()));
    using in_refs  = decltype(leaf_refs_of<typename In::value_type>(std::declval<InCell>()));
    return (
        std::is_nothrow_assignable_v<std::remove_reference_t<kumi::element_t<J, out_refs>>&,
                                     std::remove_reference_t<kumi::element_t<J, in_refs>> const&> &&
        ...);
  }(std::make_index_sequence<kumi::size_v<kwk::leaves_t<typename Out::value_type>>> {});

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_storage
    @brief Is true when reading an element of each collection and assigning one to the other are
           `noexcept`

    For a collection of records, the trait is true when both reads are `noexcept` and
    `nothrow_leaf_assign_v` is true. For any other kind, it is true when the expression
    `out[p...] = in[p...]` is `noexcept`. For two collections whose shapes are static, the trait is
    the `noexcept` specification of `kwk::copy`.

    @tparam Out the type of the collection that is written.
    @tparam In the type of the collection that is read.

    ## Example:
    @snippet{trimleft} doc/developer/storage_internals.cpp nothrow_cell_copy_v
  **/
  //====================================================================================================================
  template<typename Out, typename In>
  inline constexpr bool nothrow_cell_copy_v = []<std::size_t... I>(std::index_sequence<I...>)
  {
    if constexpr(kumi::concepts::product_type<typename Out::value_type>)
      return noexcept(std::declval<Out&>()[ std::declval<cell_position_t<I>>()... ]) &&
             noexcept(std::declval<In const&>()[ std::declval<cell_position_t<I>>()... ]) &&
             nothrow_leaf_assign_v<
                 Out,
                 In,
                 decltype(std::declval<Out&>()[ std::declval<cell_position_t<I>>()... ]),
                 decltype(std::declval<In const&>()[ std::declval<cell_position_t<I>>()... ])>;
    else
      return noexcept(std::declval<Out&>()[ std::declval<cell_position_t<I>>()... ] =
                          std::declval<In const&>()[ std::declval<cell_position_t<I>>()... ]);
  }(cell_sequence_t<In> {});

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_storage
    @brief Concept specifying a collection whose storage is writable and whose kind has no `const`
           leaf

    The collection that `kwk::copy` and `kwk::fill` write must satisfy it. The storage of a view
    over a pointer to `const` is not writable, and `mutable_leaves_v` is false for a kind with a
    `const` leaf.

    ## Example:
    @snippet{trimleft} doc/developer/storage_internals.cpp writable_cells
  **/
  //====================================================================================================================
  template<typename C>
  concept writable_cells = kwk::concepts::writable_storage<C> &&
                           mutable_leaves_v<typename std::remove_cvref_t<C>::value_type>;
}
