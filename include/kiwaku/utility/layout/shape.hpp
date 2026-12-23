//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/concepts/slicer.hpp>
#include <kiwaku/detail/identifiers.hpp>
#include <kiwaku/detail/type_traits.hpp>
#include <kiwaku/traits/dimension.hpp>
#include <kiwaku/traits/shape.hpp>
#include <kiwaku/utility/layout/detail/compare.hpp>

#include <kumi/kumi.hpp>

#include <array>

namespace kwk
{
  namespace __
  {
    // Stores the indexes of the non-trivial (non-1) dimensions, to be used as an index map.
    consteval auto squeeze_dimensions(concepts::extent auto... Dims)
    {
      struct
      {
        std::array<std::size_t, sizeof...(Dims)> data  = {};
        std::size_t                              count = {};
      } d {};

      [ & ]<std::size_t... I>(std::index_sequence<I...>)
      {
        ((void)((Dims != 1) ? (d.data[ d.count++ ] = I) : 0), ...);
      }(std::make_index_sequence<sizeof...(Dims)> {});
      return d;
    }

    // Whether a static extent is non-negative and fits the size type, a dynamic or a nested one
    // being checked apart.
    template<auto Dim> consteval bool valid_extent()
    {
      if constexpr(requires { std::in_range<kwk::config::size_type>(Dim + 0); })
        return Dim + 0 >= 0 && std::in_range<kwk::config::size_type>(Dim + 0);
      else return true;
    }
  }

  namespace __
  {
    //====================================================================================================================
    /**
      @class shape_t
      @ingroup layout-utility
      @brief Shape of a multi-dimensional container

      A shape associates each axis with its extent. Each template argument defines an entry of
      the shape:
        - an integer such as `3` is a static extent, and is stored as the empty class
          `kwk::constant<3>`.
        - `kwk::_` is a run-time extent, and is stored in a `kwk::config::size_type`.
        - a shape value such as `kwk::shape {3_c, 4_c}` is a
          [nested shape](@ref kwk_dev_extents_nested), and is stored in an object of its own
          type.

      The class stores only its run-time extents, in its base `kwk::__::as_sequence_t<Dims...>`.
      Its `sizeof` equals the total `sizeof` of these extents, or 1 when every extent is static.

      A static extent that is negative, or outside the range of `kwk::config::size_type`, fails a
      `static_assert`. An extent equal to 0 is valid, and produces a shape without positions.

      `get<I>` returns:
        - a static extent's `kwk::constant`, by value.
        - a reference to a run-time extent's stored `size_type`.
        - the nested shape for a nested entry.
        - `kwk::fixed<1>` whenever `I` is at least `ndim`.

      `shape {2_c, 3}` and `shape {2_c, 3_c}` are distinct types, because the first contains a
      run-time extent and the second contains none.

      @tparam Dims the shape's entries.
    **/
    //====================================================================================================================
    template<concepts::deep_extent auto... Dims>
    struct KIWAKU_STRUCT_ABI shape_t
        : __::self_property<shape_t<Dims...>, __::shape_id>
        , __::as_sequence_t<Dims...>
    {
      using size_type  = kwk::config::size_type;
      using shape_type = shape_t;

      static_assert((... && __::valid_extent<Dims>()),
                    "[KIWAKU] - an extent is negative or out of the range of the size type");

      //================================================================================================================
      /**
        @brief Internal type for efficient storage of hybrid static/dynamic dimensions
      **/
      //================================================================================================================
      using storage_type = as_sequence_t<Dims...>;

      // A shape is a property over itself : `shape()` exposes its own value — the cast runs here,
      // so it can reach shape_t through the enclosing layout's private bases.
      template<typename Self>
      [[nodiscard]] KIWAKU_ABI constexpr decltype(auto) shape(this Self&& self) noexcept
      {
        using self_t = __::copy_cvref_t<Self, shape_t>;
        return kwk::__::forward_like<Self>(static_cast<self_t&>(self));
      }

      //================================================================================================================
      /**
        @brief Number of entries in the shape, a nested shape counting for one
      **/
      //================================================================================================================
      static constexpr size_type ndim = sizeof...(Dims);

      //================================================================================================================
      /**
        @brief Number of dimensions in the shape once flattened
      **/
      //================================================================================================================
      static constexpr size_type flat_ndim =
          kumi::size_v<kumi::result::flatten_all_t<storage_type>>;

      //================================================================================================================
      /**
        @brief Total number of positions in the shape

        The product is computed in `size_type`, so `kwk::shape {4194304_c, 2048_c}.size()` returns
        8589934592 with a 64-bit `size_type`. A shape with no entries has size 1.
        `kwk::empty_domain` tests the extents one by one instead, since the product can overflow
        while no extent is 0.

        @return the product of all extents, flattened over the nesting.
      **/
      //================================================================================================================
      constexpr size_type size() const noexcept
      {
        // Read the dimension values directly (no bit-cast) : a fully-static shape may fold to a
        // single empty EBO byte, not bit-cast-able to a same-rank flat tuple.
        return static_cast<size_type>(kumi::prod(
            kumi::flatten_all(*this, [](auto const& e) { return static_cast<size_type>(e); }),
            size_type {1}));
      }

      //================================================================================================================
      /**
        @brief Default constructor, which sets every run-time extent to 0
      **/
      //================================================================================================================
      constexpr shape_t()
          : storage_type()
      {
      }

      //================================================================================================================
      /**
        @brief Constructor from one argument per entry

        The constructor takes part in overload resolution when `storage_type::follow_mapping`
        accepts each argument for the entry that receives it:

        | Entry | Accepted argument | Value of the entry |
        |-------|-------------------|--------------------|
        | static extent | `kwk::_` | the extent of the type |
        | static extent | a constant of the same value | the extent of the type |
        | static extent | a fully static shape | the extent of the type, without a comparison |
        | run-time extent | an integer or a constant | the argument, converted to `size_type` |
        | run-time extent | `kwk::_` | 0 |
        | fully static nested shape | `kwk::_` or a fully static shape | the extents of the type |
        | nested shape with a run-time extent | a shape of the same type | the argument |

        `kwk::shape<kwk::_, 7> {67, kwk::_}` has the extents 67 and 7, and `kwk::shape<3> {4}` and
        `kwk::shape<3> {5_c}` do not compile. When `size_type` is signed, the behavior is undefined
        if a run-time extent is negative. It is also undefined if an integer does not fit in
        `size_type`.

        @param s the arguments, one per entry of the shape.
      **/
      //================================================================================================================
      template<concepts::deep_extent... S>
        requires(sizeof...(S) == ndim) &&
                (!std::same_as<kumi::tuple<S...>, kumi::tuple<shape_t>>) &&
                (storage_type::template follow_mapping<kumi::tuple<S...>>())
      constexpr shape_t(S... s)
          : storage_type {s...}
      {
        check_extents();
      }

      //================================================================================================================
      /**
        @brief Constructor from fewer arguments than entries

        The first entries receive the arguments, and every run-time extent after the arguments
        is 0. The constructor has the constraint and the preconditions of the constructor from
        one argument per entry, applied to each argument. `kwk::shape<kwk::_, 7> {67}` has the
        extents 67 and 7, and `kwk::shape<kwk::_, kwk::_> {5}` has the extents 5 and 0.
        `kwk::shape<3, 4> {5}` and `kwk::shape<3, kwk::_> {5}` are ill-formed.

        @param s the arguments of the first entries, fewer than `ndim`.
      **/
      //================================================================================================================
      template<concepts::deep_extent... S>
        requires(sizeof...(S) < ndim) &&
                (storage_type::template follow_mapping<kumi::tuple<S...>>())
      constexpr shape_t(S... s)
          : storage_type {[ & ]<std::size_t... I>(std::index_sequence<I...>)
                          {
                            return storage_type {s..., ((void)I, kwk::_)...};
                          }(std::make_index_sequence<ndim - sizeof...(S)> {})}
      {
        check_extents();
      }

      //================================================================================================================
      /**
        @brief Assigns the extents of a shape of another type

        The assignment takes part in overload resolution when the constructor from one argument
        per entry accepts the extents of `other`. A shape of type `kwk::shape<kwk::_, kwk::_>`
        assigned from `kwk::shape<4, kwk::_> {4_c, 5}` has the extents 4 and 5, and the reverse
        assignment does not compile, as `kwk::shape<4, kwk::_> {2, 3}` does not.

        @tparam D the template arguments of the assigned shape.
        @param other the shape to assign from.
        @return a reference to this shape.
      **/
      //================================================================================================================
      template<concepts::extent auto... D>
        requires(sizeof...(D) == ndim) && (storage_type::template follow_mapping<shape_t<D...>>())
      constexpr shape_t& operator=(shape_t<D...> const& other) & noexcept
      {
        return *this = [ & ]<std::size_t... I>(std::index_sequence<I...>)
        { return shape_t {get<I>(other)...}; }(std::make_index_sequence<ndim> {});
      }

      //================================================================================================================
      /**
        @brief Compares two shapes entry by entry

        The result is `false` when `ndim` differs. Otherwise extents compare by value, so a static
        and a run-time extent of the same value are equal, and nested shapes compare by this
        operator: `kwk::shape {2_c, kwk::shape {3_c, 4_c}}` and `kwk::shape {2_c, 3_c, 4_c}` differ.
      **/
      //================================================================================================================
      template<auto... D>
      friend constexpr bool operator==(shape_t const& a, shape_t<D...> const& b) noexcept
      {
        return kwk::__::products_equal(a, b);
      }

      constexpr storage_type const& self() const { return static_cast<storage_type const&>(*this); }

      constexpr storage_type&       self() { return static_cast<storage_type&>(*this); }

      template<std::size_t I> KIWAKU_ABI friend constexpr decltype(auto) get(shape_t const& s)
      {
        if constexpr(I >= shape_t::ndim) return fixed<1>;
        else return get<I>(s.self());
      }

      template<std::size_t I> KIWAKU_ABI friend constexpr decltype(auto) get(shape_t& s)
      {
        if constexpr(I >= shape_t::ndim) return fixed<1>;
        else return get<I>(s.self());
      }

      template<typename CharT, typename Traits>
      friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                           shape_t const& s) noexcept
      {
        os << "(";
        kumi::for_each([ & ](auto e) { os << " " << e; }, s);
        return os << " )";
      }

    private:
      constexpr void check_extents() const
      {
        kumi::for_each(
            []([[maybe_unused]] auto const& e)
            {
              if constexpr(std::same_as<std::remove_cvref_t<decltype(e)>, size_type> &&
                           std::is_signed_v<size_type>)
                KIWAKU_ASSUME(e >= 0, "[KIWAKU] - an extent is negative");
            },
            self());
      }
    };

    //====================================================================================================================
    /**
      @ingroup layout-utility
      @brief Deduction guide of a shape from its constructor arguments

      An argument of type `T` gives the template argument `kwk::as_dimension_v<T>`:
        - a constant, such as `3_c`, `kwk::fixed<3>`, or a `std::integral_constant`, gives its
          `value`, in its `value_type`.
        - an integer or `kwk::_` gives `kwk::_`.
        - a shape, or another KUMI product type, gives a value-initialized object of its type.

      For `kwk::shape {2_c, 3}`, the guide therefore gives `kwk::shape<std::uint8_t {2}, kwk::_>`,
      whereas `kwk::shape<2, kwk::_>` has an `int` as first argument and is another type with the
      same static extent. Two shapes deduced from equal `kwk::constant` values have the same type,
      since the `value_type` of a constant depends on its value alone.

      Under GCC and MinGW, the guide takes a pack of arguments, and under other compilers a first
      argument followed by a pack.
    **/
    //====================================================================================================================
#if defined(SPY_COMPILER_IS_GCC) || defined(SPY_COMPILER_IS_MINGW32) ||                            \
    defined(SPY_COMPILER_IS_MINGW64)
    template<concepts::deep_extent... S>
    shape_t(S&&...) -> shape_t<as_dimension_v<std::unwrap_ref_decay_t<S>>...>;
#else
    template<concepts::deep_extent S0, concepts::deep_extent... S>
    shape_t(S0&&, S&&...) -> shape_t<as_dimension_v<std::unwrap_ref_decay_t<S0>>,
                                     as_dimension_v<std::unwrap_ref_decay_t<S>>...>;
#endif
  } // namespace __

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Alias for the shape type (natural name of the property)
  **/
  //====================================================================================================================
  template<concepts::deep_extent auto... Dims> using shape = __::shape_t<Dims...>;

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Transforms an arbitrary product type into a shape

    The function applies the shape deduction guide to the elements of `t`. Each element becomes
    an entry, and each nested product type becomes a nested shape. When `t` is a shape whose final
    entry is a nested shape that itself ends with a nested shape, the function returns `t`
    unchanged, without applying the guide. The expression `kwk::of_shape = t` is valid for any
    KUMI product type of extents `t`, since it calls the function.

    @param t the product type to transform.
    @return a shape with the values of `t`, or `t` itself.
  **/
  //====================================================================================================================
  template<kumi::concepts::product_type T> constexpr auto as_shape(T&& t)
  {
    using T_            = std::remove_cvref_t<T>;
    // A shape whose innermost group is nested is kept verbatim : the walk below would flatten it
    // onto the top level, losing a level of the block-length hierarchy.
    constexpr bool keep = concepts::shape<T_> && __::innermost_nested_v<T_>;
    if constexpr(keep) return KIWAKU_FWD(t);
    else
      return kumi::apply(
          [](auto&&... elt)
          {
            [[maybe_unused]] auto v_or_t = []<typename V>(V&& v)
            {
              if constexpr(kumi::concepts::product_type<V>) return as_shape(KIWAKU_FWD(v));
              else return KIWAKU_FWD(v);
            };
            return kwk::__::shape_t {v_or_t(KIWAKU_FWD(elt))...};
          },
          KIWAKU_FWD(t));
  }

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Squeezes a shape by removing its static extents equal to 1

    The extents to remove are selected from the template arguments alone, so a run-time extent
    equal to 1 remains: `kwk::squeeze(kwk::shape {3, 1_c, 3})` equals `kwk::shape {3, 3}`, whereas
    `kwk::squeeze(kwk::shape {3, 1, 3})` does not. The function accepts a flat shape alone.

    @param s the shape to squeeze.
    @return the shape without its static extents equal to 1.
  **/
  //====================================================================================================================
  template<auto... D> constexpr auto squeeze(shape<D...> const& s)
  {
    constexpr auto pos = __::squeeze_dimensions(D...);
    return [ & ]<std::size_t... I>(std::index_sequence<I...>)
    { return kwk::__::shape_t {get<pos.data[ I ]>(s)...}; }(std::make_index_sequence<pos.count> {});
  }

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Appends one extent to a shape

    @param s the shape to extend.
    @param N the extent of the appended last entry.
    @return the shape `s` followed by the extent `N`.
  **/
  //====================================================================================================================
  template<auto... D, concepts::extent Dim> constexpr auto add_rank(shape<D...> const& s, Dim N)
  {
    return kumi::apply([ & ](auto&&... elts) { return kwk::__::shape_t {KIWAKU_FWD(elts)..., N}; },
                       s);
  }

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Checks if two shapes describe the same positions once their static extents equal to 1
           are removed

    The result is `kwk::squeeze(a) == kwk::squeeze(b)`, so
    `kwk::equivalent(kwk::shape {3, 4}, kwk::shape {3, 1_c, 4})` is `true`. The function accepts
    flat shapes alone.

    @param a the first shape.
    @param b the second shape.
    @return `true` if both shapes describe the same data space.
  **/
  //====================================================================================================================
  template<auto... D1, auto... D2>
  constexpr bool equivalent(shape<D1...> const& a, shape<D2...> const& b)
  {
    return squeeze(a) == squeeze(b);
  }

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Checks if a shape has no positions, which is the case when a flat extent is 0

    The extents are tested one by one, since the product that `size()` computes can overflow
    while no extent is 0.

    @param s the shape.
    @return `true` if any flattened extent is 0.
  **/
  //====================================================================================================================
  template<concepts::shape Shape> constexpr bool empty_domain(Shape const& s) noexcept
  {
    return kumi::fold_left([](bool acc, auto const& e)
                           { return acc || static_cast<std::size_t>(e) == 0; },
                           kumi::flatten_all(s),
                           false);
  }

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Computes the shape of a slice from a shape and one slicer per entry

    `kwk::slice_extent` computes each extent of the result from an extent of `s` and the slicer
    of that extent. The slicers are given as a single `kumi::tuple`, or as arguments, which the
    second overload converts with `kwk::to_slicer`. The subscript of a layout calls the function
    for the shape of a [slice](@ref kwk_dev_layout_slice).

    @param s the shape to reshape.
    @param sl the slicers (a tuple of slicers, or one slicer per dimension).
    @return the shape of the sliced sub-view.
  **/
  //====================================================================================================================
  template<kwk::concepts::shape Shape, concepts::slicer... S>
  constexpr auto reshape(Shape&& s, kumi::tuple<S...> const& sl) noexcept
    requires(kumi::size_v<Shape> == sizeof...(S))
  {
    return kumi::apply(
        [](auto&&... elts)
        {
          return kwk::__::shape_t {
              slice_extent(get<0>(KIWAKU_FWD(elts)), get<1>(KIWAKU_FWD(elts)))...};
        },
        kumi::zip(s, sl));
  }

  template<kwk::concepts::shape Shape, concepts::slicer... S>
  constexpr auto reshape(Shape&& shp, S const&... sl) noexcept((... && __::is_nothrow_slicer_v<S>))
    requires(kumi::size_v<Shape> == sizeof...(S))
  {
    return reshape(shp, kumi::make_tuple(kwk::to_slicer(sl)...));
  }

  namespace __
  {
    template<std::size_t... I> constexpr auto make_shape(std::index_sequence<I...>) noexcept
    {
      return kwk::shape<((void)I, kwk::_)...> {};
    }
  }

  inline namespace literals
  {
    //====================================================================================================================
    /**
      @ingroup layout-utility
      @brief Literal operator to build a shape of run-time extents

      `4_D` is a shape of 4 run-time extents, each 0, so its `size()` is 0.

      @return a `kwk::shape` whose rank is the value of the literal and whose every dimension is
      `kwk::_` (fully dynamic).
    **/
    //====================================================================================================================
    template<char... c> inline constexpr auto operator""_D() noexcept
    {
      return kwk::__::make_shape(std::make_index_sequence<kwk::__::literal_value<c...>()> {});
    }
  }
}

#if !defined(KIWAKU_DOXYGEN_INVOKED)
template<auto... D>
struct std::tuple_size<kwk::shape<D...>> : std::integral_constant<std::size_t, sizeof...(D)>
{
};

template<std::size_t I, auto... D> struct std::tuple_element<I, kwk::shape<D...>>
{
  using type = std::remove_cvref_t<decltype(get<I>(std::declval<kwk::shape<D...>>()))>;
};

template<auto... D> struct kumi::builder<kwk::shape<D...>>
{
  using type = kwk::shape<D...>;

  template<typename... Us>
  using to = kwk::shape<kwk::as_dimension_v<std::unwrap_ref_decay_t<Us>>...>;

  template<typename... Args>
    requires requires { kwk::__::shape_t {std::declval<Args>()...}; }
  [[nodiscard]] KUMI_ABI static constexpr auto make(Args&&... args)
  {
    return kwk::__::shape_t {KUMI_FWD(args)...};
  }

  template<typename... Args> [[nodiscard]] KUMI_ABI static constexpr auto build(Args&&... args)
  {
    return kwk::__::shape_t {KUMI_FWD(args)...};
  }
};

#endif
