//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/concepts/extremum.hpp>
#include <kiwaku/concepts/slicer.hpp>
#include <kiwaku/utility/numeric/extremum.hpp>
#include <kiwaku/utility/numeric/fixed.hpp>

#include <kumi/kumi.hpp>

#include <algorithm>
#include <concepts>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace kwk
{
  namespace __
  {
    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Checks if a slicer bound is known at compile time

      The trait is true for:
      - the wildcard.
      - a compile-time constant such as `2_c`.
      - a `kwk::extremum` whose type is empty and default-constructible, as the type of
        `kwk::end` is.

      It is false for an integer and for an extremum with a run-time offset, such as `kwk::end - 1`.
      `static_slicer_v` is the conjunction of this trait over the bounds and the step of a slicer.

      @tparam T the type of the bound.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp static_bound_v
    **/
    //================================================================================================================
    template<typename T>
    inline constexpr bool static_bound_v =
        is_wildcard_v<T> || kwk::concepts::static_constant<T> ||
        (kwk::concepts::extremum<T> && std::is_empty_v<T> && std::is_default_constructible_v<T>);

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Checks if a slicer bound or step has integral values

      The trait is true for the wildcard and for an integral value or constant. For a
      `kwk::extremum`, it is true when the offset and both terms of the ratio are integral. A
      `static_assert` in `kwk::slicer` checks that it holds for both bounds and for the step. A
      slicer whose step is an extremum therefore compiles, but `run_over` does not compile on it,
      so such a slicer cannot slice a dimension.

      @tparam T the type of the bound or of the step.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp integral_bound_v
    **/
    //================================================================================================================
    template<typename T>
    inline constexpr bool integral_bound_v =
        is_wildcard_v<T> || kwk::concepts::integral_arithmetic_value<T>;
    template<kwk::concepts::extremum T>
    inline constexpr bool integral_bound_v<T> =
        kwk::concepts::integral_arithmetic_value<decltype(std::declval<T>().offset())> &&
        kwk::concepts::integral_arithmetic_value<decltype(std::declval<T>().ratio().num())> &&
        kwk::concepts::integral_arithmetic_value<decltype(std::declval<T>().ratio().denom())>;

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Checks if a slicer's bounds and step are known at compile time

      A `kwk::slicer` of such a type is default-constructible, since its type alone gives its bounds
      and its step. On an extent that is a compile-time constant too, `kwk::slice_extent` and
      `axis_origin` resolve such a slicer at compile time and return a constant, so the extent of
      the slice is in the type of its shape.

      For a `sub_slicer`, the trait is the conjunction over its two slicers. The trait is false for
      a type other than a `kwk::slicer` or a `sub_slicer`.

      @tparam T the type to test.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp static_slicer_v
    **/
    //================================================================================================================
    template<typename T> inline constexpr bool static_slicer_v = false;
    template<typename B, typename E, typename S>
    inline constexpr bool static_slicer_v<slicer<B, E, S>> =
        static_bound_v<B> && static_bound_v<E> && static_bound_v<S>;
    template<typename O, typename I>
    inline constexpr bool static_slicer_v<sub_slicer<O, I>> =
        static_slicer_v<O> && static_slicer_v<I>;

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Indices a slicer selects, in the signed 64-bit domain

      The indices are `first + k * step` for `k` from 0 to `count - 1`. A `kwk::slicer` and a
      `sub_slicer` are [resolved to a run](@ref kwk_dev_layout_slicer), by `run_over` on an extent
      and by `run_alone` without one. An `index_slicer` is never resolved to a run. On an extent,
      `kwk::slice_extent` returns the count of a slicer's run and `axis_origin` its first index.
      For a slicer whose step is known at run time, `axis_step` returns a slicer with the run's
      step.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp run
    **/
    //================================================================================================================
    struct run
    {
      std::int64_t first, count, step;
    };

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Computes the run of the indices from a start to a stop

      The run has \f$\max(0, \lceil (e - b) / s \rceil)\f$ indices. A run without an index starts
      at 0, and a run of fewer than two indices has the step 1. `run_over` calls it with the bounds
      it clamped to the extent, and `run_alone` with bounds that are not clamped.

      @param b the first index.
      @param e the stop, which the run excludes.
      @param s the step, different from zero.
      @return the run.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp run_between
    **/
    //================================================================================================================
    constexpr run run_between(std::int64_t b, std::int64_t e, std::int64_t s) noexcept
    {
      std::int64_t const n =
          (s > 0) ? (b < e ? (e - b - 1) / s + 1 : 0) : (b > e ? (e - b + 1) / s + 1 : 0);
      return {n > 0 ? b : 0, n, n > 1 ? s : 1};
    }

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Computes the run a second run selects among the indices of a first one

      The indices of `in` are positions in `out`: the result starts at the index of `out` at the
      position `in.first`, and its step is the product of the two steps. A result without an index
      starts at 0, and a result of fewer than two indices has the step 1. `run_over` and `run_alone`
      call it for a `sub_slicer`, with the run of the outer slicer and the run of the inner slicer.
      The inner slicer is resolved against the number of indices the outer slicer selects.

      @param out the run whose indices are selected.
      @param in the run of the selected positions.
      @return the run of the selected indices.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp run_within
    **/
    //================================================================================================================
    constexpr run run_within(run out, run in) noexcept
    {
      return {in.count > 0 ? out.first + in.first * out.step : 0,
              in.count,
              in.count > 1 ? out.step * in.step : 1};
    }

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Resolves a slicer bound against an extent

      A `kwk::extremum` gives the floor of `(n * factor + offset) / divisor`, whereas its
      `operator()` truncates the quotient toward zero. An integral bound gives its value, so a
      negative bound gives a negative index, a position before the first index. The result is not
      clamped to the extent. `run_over` calls it on the start and on the stop of a slicer, with `n`
      equal to the extent of the dimension, and `run_alone` with `n` equal to 0.

      @param b the bound.
      @param n the extent.
      @param open the result for a wildcard bound.
      @return the index of the bound, in the signed 64-bit domain.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp bound_at
    **/
    //================================================================================================================
    template<typename B>
    constexpr std::int64_t bound_at(B const& b, std::int64_t n, std::int64_t open) noexcept
    {
      if constexpr(is_wildcard_v<B>) return open;
      else if constexpr(kwk::concepts::extremum<B>)
      {
        std::int64_t const num = n * to_int64(b.ratio().num()) + to_int64(b.offset());
        std::int64_t const den = to_int64(b.ratio().denom());
        return num / den - ((num % den != 0 && (num < 0) != (den < 0)) ? 1 : 0);
      }
      else return to_int64(b);
    }

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Computes the run a slicer selects in a dimension

      Each bound is resolved against the extent, then clamped to `[0, n]` under a positive step and
      to `[-1, n - 1]` under a negative step. Under a positive step, a wildcard start is 0 and a
      wildcard stop is `n`. Under a negative step, they are `n - 1` and -1. `kwk::slice_extent`,
      `axis_origin`, and `axis_step` call it on the extent of the sliced dimension.

      @param slc the slicer.
      @param n the extent of the dimension.
      @return the run of the selected indices.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp run_over
    **/
    //================================================================================================================
    template<typename B, typename E, typename S>
    constexpr run run_over(slicer<B, E, S> const& slc, std::int64_t n) noexcept;
    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Computes the run a slice of a slice selects in a dimension

      The outer slicer is resolved against the extent, and the inner one against the number of
      indices the outer one selects. `run_within` combines the two runs, so the `sub_slicer`
      selects the same indices as a slice of a slice.

      @param slc the `sub_slicer`.
      @param n the extent of the dimension.
      @return the run of the selected indices.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp run_over_sub_slicer
    **/
    //================================================================================================================
    template<typename O, typename I>
    constexpr run run_over(sub_slicer<O, I> const& slc, std::int64_t n) noexcept;

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Computes, without an extent, the run that a slicer selects

      A slicer with a `kwk::extremum` bound does not compile. A wildcard start is the index 0 and
      is valid only with a positive step. A wildcard stop is the index -1 and is valid only with a
      negative step. A static step of the other sign does not compile, and the behavior is
      undefined for a run-time one. No bound is clamped: a negative start gives negative indices.
      The members `begin` and `end` of `kwk::slicer` call it, which makes a slicer whose bounds are
      independent of the extent an iterable range.

      @param slc the slicer.
      @return the run of the selected indices.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp run_alone
    **/
    //================================================================================================================
    template<typename B, typename E, typename S>
    constexpr run                                  run_alone(slicer<B, E, S> const& slc) noexcept;
    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Computes, without an extent, the run that a slice of a slice selects

      The outer slicer is resolved without an extent, and the inner one against the number of
      indices the outer one selects, so the inner slicer may have a `kwk::extremum` bound. The
      members `begin` and `end` of `sub_slicer` call it.

      @param slc the `sub_slicer`.
      @return the run of the selected indices.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp run_alone_sub_slicer
    **/
    //================================================================================================================
    template<typename O, typename I> constexpr run run_alone(sub_slicer<O, I> const& slc) noexcept;
  }

  //====================================================================================================================
  /**
    @class slicer
    @ingroup meta-utility
    @brief Selector of evenly spaced indices of a dimension, between a start and a stop

    The selected indices are `start`, `start + step`, and so on, up to the stop, which is
    excluded. A bound past the dimension is clamped to it, and an empty range gives an empty
    slice, as in NumPy. With a negative step, the indices decrease toward the stop.

    A bound written `kwk::_` extends the slice to the end of the dimension in the direction of the
    step. `kwk::end` is the extent of the dimension. A negative bound is a position before the
    first index, since `kwk::end - i` already counts from the end.

    Bounds and step are stored in a `kwk::__::compressed_tuple`, where constants such as `2_c`,
    wildcards, and `kwk::end` take no storage. A `static_assert` fails unless
    `kwk::__::integral_bound_v` is true for each bound type and for the step type. A constant
    step of zero makes the program ill-formed, and a run-time step of zero makes the behavior
    undefined.

    Slicers whose bounds are independent of the extent are iterable ranges.

    @tparam Start the start type (an integral value, a `kwk::extremum`, or the `kwk::_` wildcard).
    @tparam Stop  the stop type (an integral value, a `kwk::extremum`, or the `kwk::_` wildcard).
    @tparam Step  the step type (an integral value, or the `kwk::_` wildcard, which stands for
                  `1_c`).

    ## Example:
    @include doc/slicer.cpp
  **/
  //====================================================================================================================
  template<typename Start, typename Stop, typename Step>
  struct slicer : private __::compressed_tuple<Start, Stop, Step>
  {
    static_assert(__::integral_bound_v<Start> && __::integral_bound_v<Stop> &&
                      __::integral_bound_v<Step>,
                  "[KIWAKU] - the bounds and the step of a slicer are integral values");

    using parent = __::compressed_tuple<Start, Stop, Step>;

    constexpr slicer()
      requires(__::static_slicer_v<slicer>)
        : parent {Start {}, Stop {}, Step {}}
    {
    }

    constexpr slicer(Start b, Stop e, Step s)
        : parent {b, e, s}
    {
      if constexpr(kwk::concepts::static_constant<Step>)
        static_assert(Step::value != 0, "[KIWAKU] - the step of a slicer is not zero");
      else
      {
        KIWAKU_ASSUME(s != 0, "[KIWAKU] - the step of a slicer is not zero");
      }
    }

    constexpr slicer(Start b, Stop e, kwk::wildcard_t const&)
        : parent {b, e, fixed<1>}
    {
    }

    //================================================================================================================
    /**
      @brief Iterator over the indices that a slicer selects

      An increment adds the step of the slicer to the index. Two iterators are equal when their
      indices are, and they are ordered in the direction of the step, so `begin() < end()` holds
      for a negative step as well.
    **/
    //================================================================================================================
    struct iterator
    {
      // 64-bit signed state : the stop sentinel sits one step past the last member, past the narrow
      // index domain for base-anchored runs.
      using value_type      = std::int64_t;
      using difference_type = std::ptrdiff_t;

      value_type     i;
      value_type     s;

      constexpr bool operator==(iterator const& b) const noexcept { return i == b.i; }

      constexpr auto operator<=>(iterator const& b) const noexcept
      {
        return s >= 0 ? i <=> b.i : b.i <=> i;
      }

      constexpr iterator& operator++() noexcept
      {
        i += s;
        return *this;
      }

      constexpr iterator& operator--() noexcept
      {
        i -= s;
        return *this;
      }

      constexpr iterator operator++(int) noexcept
      {
        auto copy = *this;
        ++*this;
        return copy;
      }

      constexpr iterator operator--(int) noexcept
      {
        auto copy = *this;
        --*this;
        return copy;
      }

      friend constexpr auto operator+(iterator a, difference_type b) noexcept
      {
        return iterator {a.i + (b * a.s), a.s};
      }

      friend constexpr auto operator-(iterator a, difference_type b) noexcept
      {
        return iterator {a.i - (b * a.s), a.s};
      }

      friend constexpr auto operator+(difference_type b, iterator a) noexcept
      {
        return iterator {a.i + (b * a.s), a.s};
      }

      constexpr iterator& operator+=(difference_type b) noexcept
      {
        i += (b * s);
        return *this;
      }

      constexpr iterator& operator-=(difference_type b) noexcept
      {
        i -= (b * s);
        return *this;
      }

      constexpr difference_type operator-(iterator const& b) const noexcept
      {
        return (static_cast<difference_type>(i) - static_cast<difference_type>(b.i)) /
               static_cast<difference_type>(s);
      }

      constexpr auto operator*() const noexcept { return i; }

      constexpr auto operator[](difference_type b) const noexcept { return i + (b * s); }
    };

    //================================================================================================================
    /**
      @brief The slicer's start index

      @param self the slicer.
      @return the start index.
    **/
    //================================================================================================================
    constexpr auto     start(this auto&& self) noexcept { return get<0>(KIWAKU_FWD(self)); }

    //================================================================================================================
    /**
      @brief The slicer's (one-past-the-end) stop index

      @param self the slicer.
      @return the one-past-the-end stop index.
    **/
    //================================================================================================================
    constexpr auto     stop(this auto&& self) noexcept { return get<1>(KIWAKU_FWD(self)); }

    //================================================================================================================
    /**
      @brief The slicer's step

      @param self the slicer.
      @return the step.
    **/
    //================================================================================================================
    constexpr auto     step(this auto&& self) noexcept { return get<2>(KIWAKU_FWD(self)); }

    //================================================================================================================
    /**
      @brief The iterator at the first selected index

      @return an iterator at the first selected index.
    **/
    //================================================================================================================
    constexpr iterator begin() const noexcept
    {
      auto const r = __::run_alone(*this);
      return {.i = r.first, .s = r.step};
    }

    //================================================================================================================
    /**
      @brief The iterator past the last selected index

      @return an iterator past the last selected index.
    **/
    //================================================================================================================
    constexpr iterator end() const noexcept
    {
      auto const r = __::run_alone(*this);
      return {.i = r.first + r.count * r.step, .s = r.step};
    }

    //================================================================================================================
    /**
      @brief Selects among the indices of this slicer with another slicer

      On a dimension, `a[b]` selects what `b` selects in the slice of `a`, so `v[a[b]]` and
      `v[a][b]` have the same elements. The result has no start, stop, or step, since they depend on
      the extent it is applied to.

      @tparam S the selecting slicer type.
      @param s the selecting slicer.
      @return a slicer for the slice of a slice.
    **/
    //================================================================================================================
    template<kwk::concepts::slicer S>
    constexpr auto operator[](S const& s) const noexcept(__::is_nothrow_slicer_v<S>)
    {
      return __::sub_slicer<slicer, decltype(kwk::to_slicer(s))> {*this, kwk::to_slicer(s)};
    }

    template<std::size_t I>
      requires(I < 3)
    friend constexpr decltype(auto) get(slicer const& self) noexcept
    {
      return get<I>(static_cast<parent const&>(self));
    }

    template<std::size_t I>
      requires(I < 3)
    friend constexpr decltype(auto) get(slicer& self) noexcept
    {
      return get<I>(static_cast<parent&>(self));
    }

    template<std::size_t I>
      requires(I < 3)
    friend constexpr decltype(auto) get(slicer&& self) noexcept
    {
      return get<I>(static_cast<parent&&>(KIWAKU_FWD(self)));
    }

    template<typename CharT, typename Traits>
    friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                         slicer const& s) noexcept
    {
      return os << s.start() << ':' << s.stop() << ':' << s.step();
    }
  };

  template<typename B, typename E, typename S> slicer(B, E, S) -> slicer<B, E, S>;
  template<typename B, typename E>
  slicer(B, E, kwk::wildcard_t const&) -> slicer<B, E, constant<1>>;

  namespace __
  {
    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Slicer of a slice taken from another slice

      It selects, among the indices of the outer slicer, those at the positions the inner slicer
      selects. It is an iterable range when the outer slicer is one. The subscript of a
      `kwk::slicer` or of a `sub_slicer` returns one, with its argument converted by
      `kwk::to_slicer`. The class stores both slicers, since the run of the inner one depends on the
      extent the outer one is applied to.

      @tparam Outer the slicer type of the first slice.
      @tparam Inner the type of the slicer applied to the first slice.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp sub_slicer
    **/
    //================================================================================================================
    template<typename Outer, typename Inner> struct sub_slicer
    {
      using iterator = typename Outer::iterator;

      Outer              outer;
      Inner              inner;

      constexpr iterator begin() const noexcept
      {
        auto const r = run_alone(*this);
        return {.i = r.first, .s = r.step};
      }

      constexpr iterator end() const noexcept
      {
        auto const r = run_alone(*this);
        return {.i = r.first + r.count * r.step, .s = r.step};
      }

      template<kwk::concepts::slicer S>
      constexpr auto operator[](S const& s) const noexcept(is_nothrow_slicer_v<S>)
      {
        return sub_slicer<sub_slicer, decltype(kwk::to_slicer(s))> {*this, kwk::to_slicer(s)};
      }

      template<typename CharT, typename Traits>
      friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                           sub_slicer const& s) noexcept
      {
        return os << s.outer << '[' << s.inner << ']';
      }
    };

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Slicer of a single index, given by its 0-based coordinate in the dimension

      In a collection's [slicing subscript](@ref kwk_dev_collection_slice), each argument that is
      an index rather than a slicer becomes an `index_slicer`. To compute the coordinate of each
      such index, the collection passes a position to its [accessor](@ref kwk_dev_accessor). Along
      an axis subscripted by an index, the coordinate of this position is the index as written, and
      along every other axis it is the accessor's base index. The accessor applies its base index
      and its boundary to this position. `leading_rank_v` locates the axis of each index among the
      flat axes, and the `index_slicer` stores the coordinate the accessor computes along that
      axis.

      A slicer's bounds are 0-based whatever the base index. An index beside a slicer is a
      position, to which the base index and the boundary apply. The coordinate is not clamped to
      the extent, unlike the run of `kwk::to_slicer(i)` in a layout's subscript. A
      `KIWAKU_ASSUME` checks that the coordinate is in the dimension. It fails for any coordinate
      outside the dimension, and a boundary such as `kwk::extend` can give one.

      No run is computed for the class: `kwk::slice_extent` returns 1 for it, `kwk::slice_stride`
      the stride of its dimension, and `axis_origin` its coordinate.

      @tparam Index the coordinate type.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp index_slicer
    **/
    //================================================================================================================
    template<typename Index> struct index_slicer
    {
      Index index;
    };

    template<typename I> index_slicer(I) -> index_slicer<I>;

    template<typename B, typename E, typename S>
    constexpr run run_over(slicer<B, E, S> const& slc, std::int64_t n) noexcept
    {
      auto const         s    = to_int64(slc.step());
      bool const         down = s < 0;
      std::int64_t const low  = down ? -1 : 0;
      std::int64_t const high = down ? n - 1 : n;
      return run_between(std::clamp(bound_at(slc.start(), n, down ? high : low), low, high),
                         std::clamp(bound_at(slc.stop(), n, down ? low : high), low, high),
                         s);
    }

    template<typename O, typename I>
    constexpr run run_over(sub_slicer<O, I> const& slc, std::int64_t n) noexcept
    {
      auto const out = run_over(slc.outer, n);
      return run_within(out, run_over(slc.inner, out.count));
    }

    template<typename B, typename E, typename S>
    constexpr run run_alone(slicer<B, E, S> const& slc) noexcept
    {
      static_assert(!kwk::concepts::extremum<B> && !kwk::concepts::extremum<E>,
                    "[KIWAKU] - the indices of this slicer depend on the extent it is applied to");
      if constexpr(kwk::concepts::static_constant<S>)
        static_assert(
            (!is_wildcard_v<B> || S::value > 0) && (!is_wildcard_v<E> || S::value < 0),
            "[KIWAKU] - the indices of this slicer depend on the extent it is applied to");
      else
      {
        KIWAKU_ASSUME(
            (!is_wildcard_v<B> || to_int64(slc.step()) > 0) &&
                (!is_wildcard_v<E> || to_int64(slc.step()) < 0),
            "[KIWAKU] - the indices of this slicer depend on the extent it is applied to");
      }
      return run_between(
          bound_at(slc.start(), 0, 0), bound_at(slc.stop(), 0, -1), to_int64(slc.step()));
    }

    template<typename O, typename I> constexpr run run_alone(sub_slicer<O, I> const& slc) noexcept
    {
      auto const out = run_alone(slc.outer);
      return run_within(out, run_over(slc.inner, out.count));
    }

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Checks if a type is a compile-time constant equal to `N`

      The trait is false for a type that is not a compile-time constant, whatever the value of its
      objects. `canonical_slicer_v` is defined from it, with the constant 0 for the start and the
      constant 1 for the step.

      @tparam T the type to test.
      @tparam N the value to compare with.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp constant_equal_v
    **/
    //================================================================================================================
    template<typename T, auto N> inline constexpr bool constant_equal_v = false;
    template<kwk::concepts::static_constant T, auto N>
    inline constexpr bool                      constant_equal_v<T, N> = T::value == N;

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Checks from a slicer's type alone whether the slicer selects a whole dimension

      The trait is true for a `kwk::slicer` whose start is `kwk::_` or the constant 0, whose stop is
      `kwk::_` or `kwk::end`, and whose step is the constant 1. It is false for a slicer that
      selects the whole dimension by run-time values, and for every other type. A slice keeps a
      [nested dimension](@ref kwk_dev_extents_nested) whole, since no other selection is allowed
      on it. A `static_assert` in `kwk::slice_extent` checks the trait on the slicer of such a
      dimension.

      @tparam S the type to test.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp canonical_slicer_v
    **/
    //================================================================================================================
    template<typename S> inline constexpr bool canonical_slicer_v     = false;
    template<typename B, typename E, typename S>
    inline constexpr bool canonical_slicer_v<slicer<B, E, S>> =
        (is_wildcard_v<B> || constant_equal_v<B, 0>) &&
        (is_wildcard_v<E> || std::same_as<E, std::remove_cv_t<decltype(kwk::end)>>) &&
        constant_equal_v<S, 1>;

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Checks if a slicer's step is known at compile time

      The trait of a `sub_slicer` is the conjunction over its two slicers. The trait of any type
      other than a `kwk::slicer` or a `sub_slicer` is true, an `index_slicer` included. `axis_step`
      returns a slicer of such a type unchanged.

      @tparam S the type to test.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp static_step_v
    **/
    //================================================================================================================
    template<typename S> inline constexpr bool static_step_v = true;
    template<typename B, typename E, typename S>
    inline constexpr bool static_step_v<slicer<B, E, S>> = kwk::concepts::static_constant<S>;
    template<typename O, typename I>
    inline constexpr bool static_step_v<sub_slicer<O, I>> = static_step_v<O> && static_step_v<I>;

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Resolves the step of a slicer against the extent of a dimension

      For a run-time step, the result has wildcard bounds and the step of the run that `run_over`
      computes for `slc`. That step is 1 if the slice has fewer than two indices.
      `kwk::slice_stride` multiplies the stride by the step that a slicer stores. A slice of fewer
      than two indices by a run-time step thus keeps the stride of its dimension. `stepped` calls
      the function on each dimension.

      A slicer with a static step is returned as is, even for fewer than two indices. Its step
      stays a constant, so the step of the slice is a constant in the type of its stride. A slicer
      of a [nested dimension](@ref kwk_dev_extents_nested) is returned as is too, since
      `kwk::slice_stride` does not multiply a nested stride.

      @param dim the extent of the dimension.
      @param slc the slicer.
      @return a slicer whose step is the step of the slice.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp axis_step
    **/
    //================================================================================================================
    template<typename Dim, typename S> constexpr auto axis_step(Dim const& dim, S const& slc)
    {
      if constexpr(kumi::concepts::product_type<Dim> || static_step_v<S>) return slc;
      else return slicer {kwk::_, kwk::_, run_over(slc, to_int64(dim)).step};
    }

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Resolves each slicer's step against the extent of the dimension it slices

      The subscript of a [layout](@ref kwk_dev_layout_slice) passes the result to `kwk::restride`,
      which computes the stride of the slice. For a collection read along a curve, the member
      `placed_view` computes from the result the steps of a slice's
      [placement](@ref kwk_dev_base_space_placement), whose type is `placement_t`.

      @param shp the sliced shape.
      @param slicers the slicers, one per dimension.
      @return the results of `axis_step`, one per dimension.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp stepped
    **/
    //================================================================================================================
    template<typename Shape, typename Slicers>
    constexpr auto stepped(Shape const& shp, Slicers const& slicers)
    {
      return kumi::map(
          [](auto const& slc, auto const& dim) { return axis_step(dim, slc); }, slicers, shp);
    }

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Computes the first index of a slice along one dimension

      The result is one zero per flat axis for a [nested dimension](@ref kwk_dev_extents_nested),
      and a compile-time constant if the slicer and the extent are static. `kwk::origin` calls the
      function on each dimension of a shape to compute the first position of a
      [layout slice](@ref kwk_dev_layout_slice).

      @param dim the extent of the dimension.
      @param slc the slicer.
      @return the first index.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp axis_origin
    **/
    //================================================================================================================
    template<typename Dim, typename S> constexpr auto axis_origin(Dim const& dim, S const& slc)
    {
      if constexpr(kumi::concepts::product_type<Dim>) return kumi::map([](auto) { return 0; }, dim);
      else if constexpr(static_slicer_v<S> && kwk::concepts::static_constant<Dim>)
        return fixed<run_over(S {}, to_int64(Dim {})).first>;
      else return static_cast<kwk::config::index_type>(run_over(slc, to_int64(dim)).first);
    }

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Returns the coordinate of an `index_slicer`, the first index of its slice

      The coordinate is returned as stored, without a resolution against the extent, since a
      `KIWAKU_ASSUME` of the collection checks that it is in the dimension before the
      `index_slicer` is built. `kwk::origin` selects this overload for an index
      written beside a slicer.

      @param slc the slicer of the index.
      @return the coordinate.

      ## Example:
      @snippet{trimleft} doc/developer/slicing_internals.cpp axis_origin_index_slicer
    **/
    //================================================================================================================
    template<typename Dim, typename I>
    constexpr auto axis_origin(Dim const&, index_slicer<I> const& slc)
    {
      return slc.index;
    }
  }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief The number of indices a slicer selects in a dimension

    For a `kwk::slicer` or a `kwk::__::sub_slicer`, the result is the count of the run that
    `kwk::__::run_over` computes on the extent `dim`. It is a `kwk::constant` when `dim` and the
    slicer are static, and otherwise an integer of the type of `dim`, or a
    `kwk::config::size_type` when `dim` is a constant. For a `kwk::__::index_slicer`, the result is
    `kwk::fixed<1>`.

    A [nested](@ref kwk_dev_extents_nested) `dim` is returned unchanged, and a `static_assert`
    requires that its slicer select it whole, as `kwk::__::canonical_slicer_v` defines.
    `kwk::reshape` calls the function on each dimension of a shape.

    @param dim the extent of the dimension, or a nested extent.
    @param slc the slicer.
    @return the number of selected indices.
  **/
  //====================================================================================================================
  template<typename S>
    requires(__::is_slicer_v<S>)
  constexpr auto slice_extent(auto dim, S const& slc)
  {
    using dim_t = decltype(dim);
    if constexpr(kumi::concepts::product_type<dim_t>)
    {
      static_assert(__::canonical_slicer_v<S>,
                    "[KIWAKU] - a nested (product) axis must be selected as a whole axis : use the "
                    "wildcard kwk::_ for it, partial nested slicing is not supported");
      return dim;
    }
    else if constexpr(__::static_slicer_v<S> && kwk::concepts::static_constant<dim_t>)
      return fixed<__::run_over(S {}, __::to_int64(dim_t {})).count>;
    else
    {
      using extent_t = __::conditional_t<std::integral<dim_t>, dim_t, kwk::config::size_type>;
      return static_cast<extent_t>(__::run_over(slc, __::to_int64(dim)).count);
    }
  }

  template<typename I> constexpr auto slice_extent(auto dim, __::index_slicer<I> const&)
  {
    static_assert(!kumi::concepts::product_type<decltype(dim)>,
                  "[KIWAKU] - a nested (product) axis must be selected as a whole axis : use the "
                  "wildcard kwk::_ for it, partial nested slicing is not supported");
    return fixed<1>;
  }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief Computes the stride of a dimension after a slice

    The result is `strd` multiplied by the step of a `kwk::slicer`, or by both steps of a
    `kwk::__::sub_slicer`, and `strd` itself for a `kwk::__::index_slicer` or for a nested stride.
    The function multiplies `strd` by a constant step without conversion, and by a run-time step
    converted to `kwk::config::size_type`. A layout's subscript calls the function through
    `kwk::restride`, on the slicers that `kwk::__::stepped` returns.

    @param strd the stride of the dimension.
    @param slc the slicer.
    @return the stride of the sliced dimension.
  **/
  //====================================================================================================================
  template<typename B, typename E, typename S>
  constexpr auto slice_stride(auto strd, slicer<B, E, S> const& slc)
  {
    // A nested (product) stride belongs to a whole axis : passed through unmultiplied.
    if constexpr(kumi::concepts::product_type<std::remove_cvref_t<decltype(strd)>>) return strd;
    else if constexpr(concepts::static_constant<S>) return slc.step() * strd;
    else return static_cast<kwk::config::size_type>(slc.step()) * strd;
  }

  template<typename O, typename I>
  constexpr auto slice_stride(auto strd, __::sub_slicer<O, I> const& slc)
  {
    return slice_stride(slice_stride(strd, slc.outer), slc.inner);
  }

  template<typename I> constexpr auto slice_stride(auto strd, __::index_slicer<I> const&)
  {
    return strd;
  }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief The first position of a slice, one coordinate per dimension

    Each coordinate is the result of `kwk::__::axis_origin` on an extent of `s` and on its slicer.
    The second overload converts each slicer with `kwk::to_slicer` first. A layout's subscript
    returns this position together with the slice's layout. The sliced layout starts
    at the slot that this position has in the original layout.

    @tparam Shape the shape type.
    @tparam S the slicer types, one per dimension.
    @param s the shape.
    @param sl the slicers.
    @return a `kumi::tuple` of the first coordinates, one per dimension.
  **/
  //====================================================================================================================
  template<kwk::concepts::shape Shape, concepts::slicer... S>
  constexpr auto origin(Shape&& s, kumi::tuple<S...> const& sl) noexcept
    requires(kumi::size_v<Shape> == sizeof...(S))
  {
    return kumi::apply(
        [](auto&&... elts)
        {
          return kumi::tuple {
              __::axis_origin(get<0>(KIWAKU_FWD(elts)), get<1>(KIWAKU_FWD(elts)))...};
        },
        kumi::zip(s, sl));
  }

  template<kwk::concepts::shape Shape, concepts::slicer... S>
  constexpr auto origin(Shape&& shp, S const&... sl) noexcept((... && __::is_nothrow_slicer_v<S>))
    requires(kumi::size_v<Shape> == sizeof...(S))
  {
    return origin(shp, kumi::make_tuple(kwk::to_slicer(sl)...));
  }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief The single index `i`

    @param i the index to select.
    @return the slicer selecting only `i`.
  **/
  //====================================================================================================================
  constexpr auto at(std::integral auto i) { return kwk::to_slicer(i); }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief Every `s`-th index, from the last one down for a negative `s`

    @param s the step between selected indices.
    @return the slicer selecting every `s`-th index.
  **/
  //====================================================================================================================
  constexpr auto every(std::integral auto s) { return kwk::slicer {kwk::_, kwk::_, s}; }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief The first `i` indices

    @param i the count of leading indices.
    @return the slicer selecting `[0, i)`.
  **/
  //====================================================================================================================
  constexpr auto first(std::integral auto i) { return kwk::slicer {fixed<0>, i, fixed<1>}; }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief The last `i` indices

    @param i the count of trailing indices.
    @return the slicer selecting `[end - i, end)`.
  **/
  //====================================================================================================================
  constexpr auto last(std::integral auto i)
  {
    return kwk::slicer {kwk::end - i, kwk::end, fixed<1>};
  }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief All indices from `i` onward

    @param i the index to start from.
    @return the slicer selecting `[i, end)`.
  **/
  //====================================================================================================================
  constexpr auto drop_first(std::integral auto i) { return kwk::slicer {i, kwk::end, fixed<1>}; }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief All indices up to `i` from the end

    @param i the count of trailing indices to drop.
    @return the slicer selecting `[0, end - i)`.
  **/
  //====================================================================================================================
  constexpr auto drop_last(std::integral auto i)
  {
    return kwk::slicer {fixed<0>, kwk::end - i, fixed<1>};
  }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief The contiguous range `[b, e)`

    @param b the start index.
    @param e the (one-past-the-end) stop index.
    @return the slicer selecting `[b, e)`.
  **/
  //====================================================================================================================
  template<typename Start, typename Stop> constexpr auto between(Start b, Stop e)
  {
    return kwk::slicer {b, e, fixed<1>};
  }
}

#if !defined(KIWAKU_DOXYGEN_INVOKED)
template<typename B, typename E, typename S>
struct std::tuple_size<kwk::slicer<B, E, S>> : std::integral_constant<std::size_t, 3>
{
};

template<std::size_t I, typename B, typename E, typename S>
struct std::tuple_element<I, kwk::slicer<B, E, S>>
{
  using type = decltype(get<I>(std::declval<kwk::slicer<B, E, S>>()));
};

namespace kwk
{
  template<typename Start, typename Stop, typename Step>
    requires((!kwk::concepts::integral_arithmetic_value<Start> && !kwk::concepts::extremum<Start> &&
              !kwk::is_wildcard_v<Start>) &&
             (!kwk::concepts::integral_arithmetic_value<Stop> && !kwk::concepts::extremum<Stop> &&
              !kwk::is_wildcard_v<Stop>) &&
             (!kwk::concepts::integral_arithmetic_value<Step> && !kwk::is_wildcard_v<Step>))
  struct slicer<Start, Stop, Step>
  {
    constexpr slicer(Start&& b, Stop&& e, Step&& s) = delete;

    static constexpr bool valid_start =
        (kwk::concepts::integral_arithmetic_value<Start> || kwk::concepts::extremum<Start>);
    static constexpr bool valid_stop =
        (kwk::concepts::integral_arithmetic_value<Stop> || kwk::concepts::extremum<Stop>);
    static constexpr bool valid_step = kwk::concepts::integral_arithmetic_value<Step>;

    static_assert(valid_start,
                  "[KIWAKU] - Start must either model kwk::concepts::arithmetic_integral_value or "
                  "kwk::concepts::extremum");
    static_assert(valid_stop,
                  "[KIWAKU] - Stop must either model kwk::concepts::arithmetic_integral_value or "
                  "kwk::concepts::extremum");
    static_assert(valid_step,
                  "[KIWAKU] - Step must model kwk::concepts::arithmetic_integral_value");
  };
}
#endif
