//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/detail/abi.hpp>
#include <kiwaku/detail/type_traits.hpp>
#include <kiwaku/detail/self_property.hpp>

#include <type_traits>
#include <utility>

namespace kwk
{
  namespace __
  {
    //================================================================================================================
    // The SPLICE RULE : where the record axis (the leaf axis of a product kind) splices into the
    // ordered list of the space's spatial axes (slowest to fastest). The three rules are the three
    // arrangements :
    //   + splice_first       : the record axis is FIRST  — SoA (each leaf a contiguous fiber).
    //   + splice_penultimate : the record axis is PENULTIMATE — AoSoA (the field run is grouped
    //     into blocks over the last spatial axis).
    //   + splice_last        : the record axis is LAST   — AoS (records interleaved).
    //
    // The rule is a fact of the storage-order OPTION (a type parameter, not of the descriptor) :
    // two orders that pace the spatial axes the same way (the same descriptor) can still differ
    // in the record axis' splice position, and are then distinct option types. A scalar space
    // carries no record axis, so the rule is unobservable there.
    //================================================================================================================
    struct splice_first
    {
    };
    struct splice_penultimate
    {
    };
    struct splice_last
    {
    };
  } // namespace __

  //====================================================================================================================
  /**
    @class storage_order_descriptor
    @ingroup layout-utility
    @brief Storage Order descriptor

    A compile-time structural object holding a function pointer to a dimension mapping rule.
    It is dimension-agnostic and evaluates the permutation when combined with a shape to produce
    a stride.
  **/
  //====================================================================================================================
  struct storage_order_descriptor
  {
    using generator_t                    = int (*)(int, int);
    generator_t generator                = nullptr;

    consteval storage_order_descriptor() = default;

    //================================================================================================================
    /**
      @brief Construct a storage order from a stateless lambda.

      @param f A stateless function taking (index, ndim) and returning the dimension mapping.
    **/
    //================================================================================================================
    template<typename Func>
      requires(std::is_empty_v<Func>)
    consteval storage_order_descriptor(Func f)
        : generator(static_cast<generator_t>(f))
    {
    }

    //================================================================================================================
    /**
      @brief Functional interface

      Computes the order of physical storage for a given dimension.

      @param i    Dimension index
      @param ndim Number of dimensions
      @return The dimension index where to find the actual size.
    **/
    //================================================================================================================
    constexpr int  operator()(int i, int ndim) const { return generator(i, ndim); }

    constexpr bool operator==(storage_order_descriptor const&) const noexcept = default;
  };

  // Canonical dimension-mapping descriptors. Both the `row_major_order` / `column_major_order`
  // presets and the `<<` printer below derive from these *same* constants, so their function
  // pointers compare equal by construction (two behaviourally-identical but separately-written
  // stateless lambdas would NOT have equal converted function pointers).
  inline constexpr storage_order_descriptor __row_major_desc    = [](int i, int) { return i; };
  inline constexpr storage_order_descriptor __column_major_desc = [](int i, int n)
  { return n - 1 - i; };

  //====================================================================================================================
  /**
    @class storage_order_option
    @ingroup layout-utility
    @brief Compile-time storage order option

    An empty (EBO-able) option carrying a `storage_order_descriptor` as a non-type template
    parameter and a splice rule as a type parameter — the order is a compile-time permutation of
    the dimensions plus the record axis' splice position among them, so storing it in a
    collection costs zero bytes and threading it to the topology's read is a zero-cost,
    compile-time-typed argument. The presets `kwk::row_major_order`, `kwk::column_major_order`,
    `kwk::soa_order` and `kwk::aos_order` are values of this type.

    @tparam O the storage order descriptor carried by the option.
    @tparam Rule the splice rule (the record axis' position among the spatial axes) :
            `__::splice_first` (the default), `__::splice_penultimate` or `__::splice_last`.

    ## Example:
    @include doc/layout.cpp
  **/
  //====================================================================================================================
  template<storage_order_descriptor O, typename Rule = __::splice_first>
  struct storage_order_option
      : __::self_property<storage_order_option<O, Rule>, __::storage_order_id>
  {
    //================================================================================================================
    /**
      @brief The storage order descriptor carried by the option

      The function-pointer NTTP is the option's spatial fact. The member is NOT named `order` :
      that name belongs to the `order()` member below, matching the `kind()` / `shape()` idiom.
    **/
    //================================================================================================================
    static constexpr storage_order_descriptor desc = O;

    consteval operator storage_order_descriptor() const { return O; }

    consteval storage_order_option() {}

    consteval storage_order_option(auto) {}

    //================================================================================================================
    /**
      @brief Exposes the storage order as its own property

      A storage order is a property over itself : `order()` exposes its own value, so a
      collection reads every layout uniformly through `order()`.

      @tparam Self the option's own type (value, lvalue or rvalue reference).
      @param self the option to expose.
      @return the option itself, forwarded with the value category of `self`.
    **/
    //================================================================================================================
    template<typename Self>
    [[nodiscard]] KWK_ABI constexpr decltype(auto) order(this Self&& self) noexcept
    {
      using self_t = __::copy_cvref_t<Self, storage_order_option>;
      return std::forward_like<Self>(static_cast<self_t&>(self));
    }

    template<storage_order_descriptor P, typename R>
    constexpr bool operator==(storage_order_option<P, R> const&) const noexcept
    {
      return O == P && std::is_same_v<Rule, R>;
    }

    template<typename CharT, typename Traits>
    friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                         storage_order_option const&) noexcept
    {
      if constexpr(O == __row_major_desc)
      {
        if constexpr(std::is_same_v<Rule, __::splice_first>)
          return os << "Storage Order : Row Major";
        else if constexpr(std::is_same_v<Rule, __::splice_penultimate>)
          return os << "Storage Order : AoSoA";
        else return os << "Storage Order : Custom";
      }
      else if constexpr(O == __column_major_desc)
      {
        if constexpr(std::is_same_v<Rule, __::splice_last>)
          return os << "Storage Order : Column Major";
        else return os << "Storage Order : Custom";
      }
      else return os << "Storage Order : Custom";
    }
  };

  template<typename SO> storage_order_option(SO) -> storage_order_option<SO {}>;

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Row-major storage order : the last dimension is the fastest (stride 1)
  **/
  //====================================================================================================================
  inline constexpr storage_order_option<__row_major_desc, __::splice_first>   row_major_order {};

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Column-major storage order : the first dimension is the fastest (stride 1)
  **/
  //====================================================================================================================
  inline constexpr storage_order_option<__column_major_desc, __::splice_last> column_major_order {};

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief SoA (structure-of-arrays) storage order : each flattened leaf is a contiguous fiber.

    SoA / AoS storage-order tags — public, user-facing constants. Both are *values* of the same
    `storage_order_option<...>` type as `row_major_order` / `column_major_order`, so they double
    as the bundle's order tag AND the layout storage-order option. SoA (structure-of-arrays /
    per-*leaf* contiguous) is the canonical default and splices the record axis FIRST (the
    row-major descriptor); AoS (array-of-structures / interleaved records) splices it LAST (the
    column-major descriptor), which transposes a product kind so its leaf axis becomes the fast
    one.
  **/
  //====================================================================================================================
  inline constexpr storage_order_option<__row_major_desc, __::splice_first>   soa_order {};

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief AoS (array-of-structures) storage order : product records are interleaved.
  **/
  //====================================================================================================================
  inline constexpr storage_order_option<__column_major_desc, __::splice_last> aos_order {};

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief AoSoA (array-of-structures-of-arrays) storage order : the field run is grouped into
    blocks over the last spatial axis

    The spatial axes pace as for SoA (the identity / row-major descriptor), but the record axis
    splices PENULTIMATE — just before the last spatial axis — so the product record is stored as
    blocks of a SoA field run over that axis. It is a byte-world arrangement distinct from SoA on
    a flat shape (which SoA reads flat) : the descriptor is shared with `soa_order`, the splice
    rule is what makes the two option types differ.
  **/
  //====================================================================================================================
  inline constexpr storage_order_option<__row_major_desc, __::splice_penultimate> aosoa_order {};

  namespace __
  {
    // The concrete storage-order *types* behind the public `kwk::soa_order` / `kwk::aos_order` /
    // `kwk::aosoa_order` constants (a constexpr namespace-scope variable is const-qualified, so
    // the cv is stripped).
    using soa_order_t   = std::remove_cv_t<decltype(kwk::soa_order)>;
    using aos_order_t   = std::remove_cv_t<decltype(kwk::aos_order)>;
    using aosoa_order_t = std::remove_cv_t<decltype(kwk::aosoa_order)>;
  }
}
