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

  // The AoSoA descriptor : the identity (row-major) spatial permutation — it is a DISTINCT
  // function pointer from `__row_major_desc` (a separately-written stateless lambda), so
  // `aosoa_order` is a distinct storage-order type from `soa_order` even though both pace the
  // spatial axes the same way : what differs is the field axis' position, read off the type below.
  inline constexpr storage_order_descriptor __aosoa_desc = [](int i, int) { return i; };

  //====================================================================================================================
  /**
    @class storage_order_option
    @ingroup layout-utility
    @brief Compile-time storage order option

    An empty (EBO-able) option carrying a `storage_order_descriptor` as a non-type template
    parameter — the order is a compile-time permutation of the dimensions, so storing it in a
    collection costs zero bytes and threading it to the topology's read is a zero-cost,
    compile-time-typed argument. The presets `kwk::row_major_order`, `kwk::column_major_order`,
    `kwk::soa_order` and `kwk::aos_order` are values of this type.

    @tparam O the storage order descriptor carried by the option.

    ## Example:
    @include doc/layout.cpp
  **/
  //====================================================================================================================
  template<storage_order_descriptor O>
  struct storage_order_option : __::self_property<storage_order_option<O>, __::storage_order_id>
  {
    //================================================================================================================
    /**
      @brief The storage order descriptor carried by the option

      The function-pointer NTTP is the option's single fact. The member is NOT named `order` :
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

    template<storage_order_descriptor P>
    constexpr bool operator==(storage_order_option<P> const&) const noexcept
    {
      return O == P;
    }

    template<typename CharT, typename Traits>
    friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                         storage_order_option const&) noexcept
    {
      if constexpr(O == __row_major_desc) return os << "Storage Order : Row Major";
      else if constexpr(O == __column_major_desc) return os << "Storage Order : Column Major";
      else if constexpr(O == __aosoa_desc) return os << "Storage Order : AoSoA";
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
  inline constexpr storage_order_option<__row_major_desc>    row_major_order {};

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Column-major storage order : the first dimension is the fastest (stride 1)
  **/
  //====================================================================================================================
  inline constexpr storage_order_option<__column_major_desc> column_major_order {};

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief SoA (structure-of-arrays) storage order : each flattened leaf is a contiguous fiber.

    SoA / AoS storage-order tags — public, user-facing constants. Both are *values* of the same
    `storage_order_option<...>` type as `row_major_order` / `column_major_order`, so they double
    as the bundle's order tag AND the layout storage-order option. SoA (structure-of-arrays /
    per-*leaf* contiguous) is the canonical default and maps to the row-major descriptor; AoS
    (array-of-structures / interleaved records) maps to the column-major descriptor, which
    transposes a product kind so its leaf axis becomes the fast one.
  **/
  //====================================================================================================================
  inline constexpr storage_order_option<__row_major_desc>    soa_order {};

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief AoS (array-of-structures) storage order : product records are interleaved.
  **/
  //====================================================================================================================
  inline constexpr storage_order_option<__column_major_desc> aos_order {};

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief AoSoA (array-of-structures-of-arrays) storage order : the field run is grouped into
    blocks over the innermost axis

    The spatial axes pace as for SoA (the identity / row-major permutation), but the field axis
    sits just before the innermost axis, so the product record is stored as blocks of a SoA field
    run over the innermost axis. It is a byte-world arrangement distinct from SoA on a flat shape
    (which SoA reads flat) and identical to the tiled SoA reading over a nested shape.
  **/
  //====================================================================================================================
  inline constexpr storage_order_option<__aosoa_desc>        aosoa_order {};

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
