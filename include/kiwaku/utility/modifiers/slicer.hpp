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
#include <kiwaku/utility/numeric/extremum.hpp>
#include <kiwaku/utility/numeric/fixed.hpp>

#include <kumi/kumi.hpp>

#include <cstdint>
#include <type_traits>

namespace kwk
{
  namespace __
  {
    template<typename S, typename D> constexpr auto handle(S const& s, D dim, auto def)
    {
      if constexpr(std::is_invocable_v<S, D>) return s(dim);
      else if constexpr(kwk::concepts::integral_arithmetic_value<S>) return s;
      else return def;
    }

    // The magnitude of a signed or constant-wrapped integral, read through its OWN signedness :
    // a `kwk::fixed<...>` constant is a CLASS type, so it unwraps to its `value_type` first (a
    // negative constant would otherwise rate unsigned by `is_signed_v` on the wrapper itself and
    // fold nothing); a signed type then folds for its absolute value; an unsigned (count-typed)
    // value never reaches the sign fold, so the -Wtype-limits always-false comparison and the
    // negation wrap are never instantiated.
    template<typename T> constexpr auto mag(T v) noexcept
    {
      if constexpr(concepts::static_constant<T>) return mag(static_cast<typename T::value_type>(v));
      else if constexpr(std::is_signed_v<T>) return (v < 0) ? -v : v;
      else return v;
    }

    // The slot count of a run of `|span|` positions stepped by `|s|` : the ceil-division of the
    // span by an absolute step — the domain a slicer's range is resolved against when it
    // composes or sizes. Both operands are folded to magnitudes here, so a REVERSED run (a
    // negative span, a negative step, or both) sizes against the run's absolute length and
    // rate; `slice_extent`, which passes positive spans, is a no-op. A null step degenerates
    // to 0 slots (a null stride selects nothing).
    template<typename Span, typename Step> constexpr auto ceil_div(Span span, Step s) noexcept
    {
      auto const sp = mag(span);
      auto const w  = mag(s);
      return (w == 0) ? 0 : ((sp % w != 0) + sp / w);
    }

  }

  //====================================================================================================================
  /**
    @class slicer
    @ingroup meta-utility
    @brief A sub-range selector along one or more dimensions.

    A `slicer{start, stop, step}` selects a strided run of indices and is itself an iterable
    range. Any argument may be the `kwk::_` wildcard : a missing start is 0, a missing stop is
    `kwk::end`, a missing step is 1. Convenience factories (`kwk::at`, `kwk::every`,
    `kwk::first`, `kwk::last`, `kwk::between`, ...) and shape/stride transforms (`kwk::reshape`,
    `kwk::restride`, `kwk::origin`) build sub-views of a container or index space.

    @tparam Start the start type (an integral value, an `kwk::extremum`, or the `kwk::_`
                  wildcard).
    @tparam Stop the stop type (an integral value, an `kwk::extremum`, or the `kwk::_` wildcard).
    @tparam Step the step type (an integral value or the `kwk::_` wildcard).

    ## Example:
    @include doc/slicer.cpp
  **/
  //====================================================================================================================
  template<typename Start, typename Stop, typename Step>
  struct slicer : private __::compressed_tuple<Start, Stop, Step>
  {
    using parent = __::compressed_tuple<Start, Stop, Step>;

    constexpr slicer(Start b, Stop e, Step s)
        : parent {b, e, s}
    {
    }

    constexpr slicer(Start b, kwk::wildcard_t const&, Step s)
        : parent {b, kwk::end, s}
    {
    }

    constexpr slicer(Start b, Stop e, kwk::wildcard_t const&)
        : parent {b, e, fixed<1>}
    {
    }

    constexpr slicer(kwk::wildcard_t const&, Stop e, Step s)
        : parent {fixed<0>, e, s}
    {
    }

    constexpr slicer(Start b, kwk::wildcard_t const&, kwk::wildcard_t const&)
        : parent {b, kwk::end, fixed<1>}
    {
    }

    constexpr slicer(kwk::wildcard_t const&, Stop e, kwk::wildcard_t const&)
        : parent {fixed<0>, e, fixed<1>}
    {
    }

    constexpr slicer(kwk::wildcard_t const&, kwk::wildcard_t const&, Step s)
        : parent {fixed<0>, kwk::end, s}
    {
    }

    constexpr slicer(kwk::wildcard_t const&, kwk::wildcard_t const&, kwk::wildcard_t const&)
        : parent {fixed<0>, kwk::end, fixed<1>}
    {
    }

    //================================================================================================================
    /**
      @brief The slicer's iterator : steps through the selected indices by `step`
    **/
    //================================================================================================================
    struct iterator
    {
      // The iteration state runs in the 64-bit signed domain : the (one-past-the-end) stop is a
      // sentinel one composed step past the last member, and a base-anchored run (`indexes` over
      // a nonzero origin) pushes that sentinel one past the narrow index domain even though the
      // members themselves still fit in it. The elements widen exactly; the members' values are
      // unchanged.
      using value_type      = std::int64_t;
      using difference_type = std::ptrdiff_t;

      value_type     i;
      value_type     s;

      constexpr bool operator==(iterator const& b) const noexcept
      {
        // The sentinel compares along the direction of travel : an ascending run (positive
        // step) walks up to its stop, a descending run (negative step) walks down to it — a
        // stop-exclusive run in both directions. Without the sign probe a reversed run would
        // read `i >= b.i` with `end.i < begin.i` as already-at-the-end and iterate nothing.
        return (s >= 0) ? (i >= b.i) : (i <= b.i);
      }

      constexpr auto      operator<=>(iterator const& b) const noexcept { return i <=> b.i; }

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
    constexpr auto     start(this auto&& self) noexcept { return get<0>(KWK_FWD(self)); }

    //================================================================================================================
    /**
      @brief The slicer's (one-past-the-end) stop index

      @param self the slicer.
      @return the one-past-the-end stop index.
    **/
    //================================================================================================================
    constexpr auto     stop(this auto&& self) noexcept { return get<1>(KWK_FWD(self)); }

    //================================================================================================================
    /**
      @brief The slicer's step

      @param self the slicer.
      @return the step.
    **/
    //================================================================================================================
    constexpr auto     step(this auto&& self) noexcept { return get<2>(KWK_FWD(self)); }

    //================================================================================================================
    /**
      @brief The iterator at the first selected index

      @param self the slicer.
      @return an iterator at the first selected index.
    **/
    //================================================================================================================
    constexpr iterator begin(this auto&& self) noexcept
    {
      return {.i = static_cast<iterator::value_type>(self.process_start()),
              .s = static_cast<iterator::value_type>(self.step())};
    }

    //================================================================================================================
    /**
      @brief The iterator at the (one-past-the-end) stop index

      @param self the slicer.
      @return an iterator at the one-past-the-end stop index.
    **/
    //================================================================================================================
    constexpr iterator end(this auto&& self) noexcept
    {
      static_assert(!kwk::concepts::extremum<Stop>,
                    "[KWK] - Can't iterate over a slicer with non-finite upper bound");
      return {.i = static_cast<iterator::value_type>(self.stop()),
              .s = static_cast<iterator::value_type>(self.step())};
    }

    //================================================================================================================
    /**
      @brief The concrete start index, resolving an `extremum` start against the space

      @tparam Self the slicer's own type.
      @param self the slicer.
      @return the concrete start index.
    **/
    //================================================================================================================
    template<typename Self> constexpr auto process_start(this Self&& self) noexcept
    {
      if constexpr(kwk::concepts::extremum<Start>) return self.start()(0);
      else return self.start();
    }

    //================================================================================================================
    /**
      @brief The concrete stop index, resolved against the space extent `e`

      A concrete stop is clamped to `e`; an `extremum` stop (e.g. `kwk::end`) is evaluated
      against it. When both the stop and `e` are extrema there is no concrete boundary to close
      against yet — the composed slicer keeps the (inner) extremum stop and the next composition
      step resolves it.

      @tparam Self the self type.
      @tparam E the space extent type.
      @param e the space extent.
      @return the concrete stop index.
    **/
    //================================================================================================================
    template<typename Self, typename E> constexpr auto process_end(this Self&& self, E e) noexcept
    {
      // Both the stop and a concrete extent live in the signed index domain, so a direct
      // comparison is -Wsign-compare clean; an unsigned concrete extent (a `size_t` literal) is
      // compared in a signed type of the same width.
      bool cond;
      if constexpr(std::integral<E>) cond = self.stop() < static_cast<std::make_signed_t<E>>(e);
      else cond = self.stop() < e;
      if constexpr(!kwk::concepts::extremum<Stop> && kwk::concepts::extremum<E>)
        return e(self.stop() - self.process_start() / self.step());
      else if constexpr(kwk::concepts::extremum<Stop> && kwk::concepts::extremum<E>) return e;
      else return self.stop() * cond + e * (1 - cond);
    }

    //================================================================================================================
    /**
      @brief Selects a sub-run of this slicer with another slicer

      @tparam Self the slicer's own type.
      @tparam Slc the selecting slicer type.
      @param self the slicer.
      @param s the selecting slicer.
      @return the composed sub-run slicer.
    **/
    //================================================================================================================
    template<typename Self, kwk::concepts::slicer Slc>
    constexpr auto operator[](this Self&& self, Slc s) noexcept
    {
      return self[ to_slicer(s) ];
    }

    template<typename Self, typename B, typename E, typename S>
    constexpr auto operator[](this Self&& self, slicer<B, E, S> const& slc) noexcept
    {
      // The composed run keeps the OUTER run's spatial extent and steps the inner slicer along
      // it : the inner `start` / `stop` are slot descriptors over that run's emit index set.
      //
      //   - a CONCRETE descriptor is an emit index of the outer run itself, so it maps straight
      //     back by the outer step (`kwk::slicer{2, 6, 2}` on a length-7 range selects emits
      //     2 and 4);
      //   - an `extremum` descriptor (e.g. `kwk::end`, `kwk::end - i`) is written against an
      //     emit COUNT, so it resolves against the composed run's slot count
      //     `slots = ceil(span, outer_step * inner_step)` and maps back by the composed step.
      //     Both are clipped into `[0, slots]`, so an `end - i` deeper than the run reads as
      //     its start, and the stop is clamped onto the concrete outer stop. A stop-side
      //     extremum deferred by a previous composition (`kwk::every(2)[kwk::drop_last(1)]`)
      //     stays a descriptor and composes identically; a START-side extremum defers only
      //     through another concrete bound — with an extremum outer stop (the fallback branch)
      //     it resolves eagerly at 0, as before.
      //
      // When the outer stop is itself an extremum there is no concrete extent to build the slot
      // domain from : the composition keeps the zero-resolution fallback (bounds already
      // absolute) and lets the next composition resolve the descriptors.
      if constexpr(kwk::concepts::extremum<decltype(self.stop())>)
      {
        return kwk::slicer {self.process_start() + slc.process_start() * self.step(),
                            self.process_end(slc.stop()),
                            self.step() * slc.step()};
      }
      else
      {
        auto const step      = self.step();
        auto const sstep     = step * slc.step();

        // The direction probes read a step through its own signedness — a `kwk::fixed<...>`
        // constant through its `value_type` (a negative constant rated unsigned by
        // `is_signed_v` on the wrapper itself), an unsigned step cannot be negative, that
        // always-false comparison is folded out before it can trip -Wtype-limits.
        auto const step_down = []<typename St>(St s) -> bool
        {
          if constexpr(concepts::static_constant<St>)
            return static_cast<typename St::value_type>(s) < 0;
          else if constexpr(std::is_signed_v<St>) return s < 0;
          else return false;
        };

        // The OUTER run's travel direction fixes the slot domain : the outer span is measured
        // along the direction the outer run EMITS — `stop - start` positions for an ascending
        // run, `start + 1` for a descending one (which descends to zero-inclusive, the
        // `slice_extent` counting convention) — and the stop clamp convention below.
        auto const descending = step_down(step);

        // The composed slot domain, read in the signed 64-bit domain : the outer run's start and
        // stop may sit one past the narrow index domain (a base-anchored `indexes` stop, or a
        // descending run from its top), so the span, the slot count and the spatial mapping size
        // in the widened domain — an in-domain run sizes identically. The inner descriptors
        // (extremum or concrete) resolve against it and the clamps compare it, warning-clean
        // whatever the storage type of the outer bounds — an unsigned-typed bound must not
        // promote a negative slot into the unsigned domain or trip -Wsign-compare. The span is
        // the run's own length along the direction of travel : `stop - start` positions for an
        // ascending run, `start + 1` for a descending one, which descends to zero-INCLUSIVE
        // (the `slice_extent` counting convention) — 7 slots for `{6, 0, -1}`. Absolute spans
        // and steps are folded into `__::ceil_div`, so a reversed run's span sizes against the
        // magnitude of its step.
        auto const slot       = [](auto v) { return static_cast<std::int64_t>(v); };
        auto const span       = descending ? (slot(self.process_start()) + 1)
                                           : (slot(self.stop()) - slot(self.process_start()));
        auto const slots      = slot(__::ceil_div(span, slot(sstep)));

        auto const lo         = slot(__::handle(slc.start(), slots, fixed<0>));
        auto const hi         = slot(__::handle(slc.stop(), slots, slots));
        auto const clo = (lo < 0) ? 0 : ((kwk::concepts::extremum<B> && lo > slots) ? slots : lo);
        // A negative stop is out of band for an ASCENDING composed run: no emitted index lies
        // below zero, so it clamps to the run's start (select nothing past it). A DESCENDING
        // composed run walks into negative territory naturally : its stop is the exclusive
        // floor below its last member (`{1,-1,-1}` iterates {1, 0}), so the negative slot is
        // the run's true stop and must be kept. The composed direction is the sign of the
        // composed step — not the outer step : `indexes(0)` (`{0,7,1}`) composing a reversed
        // inner run ascends outward while the composed run itself descends.
        auto const composed_down = step_down(sstep);
        auto const chi       = (hi < 0) ? (composed_down ? hi : 0)
                                        : ((kwk::concepts::extremum<E> && hi > slots) ? slots : hi);

        // Map a slot onto the spatial index : a concrete descriptor is an outer emit (outer
        // step); an extremum descriptor is an emit count of the composed run (composed step).
        // Every operand goes through the signed `slot()` so an unsigned bound or step never
        // pulls the composed index into the unsigned domain; both land as 64-bit signed.
        auto const start     = slot(self.process_start()) +
                               clo * (kwk::concepts::extremum<B> ? slot(sstep) : slot(step));
        auto const stop      = slot(self.process_start()) +
                               chi * (kwk::concepts::extremum<E> ? slot(sstep) : slot(step));

        // Clamp the composed stop onto the outer run, compared in the signed domain. An
        // ascending run may not select past its (exclusive) stop, so an over-shooting stop is
        // pulled back onto it. A descending run walks the OTHER way : its stop is the exclusive
        // bound below the run, one composed step under its last member, so a too-deep slot
        // clamp lands on the outer stop minus one composed step (`upper - |sstep|`). The
        // magnitude and the outer bound run in the widened signed domain : a composed step of
        // INT_MIN or a descending stop slot near INT_MIN would otherwise wrap the negation and
        // the subtraction in the narrow index_type. The composed stop lands in the same domain
        // the iterator carries, so a base-anchored run composes without narrowing its stop.
        auto const upper     = slot(self.stop());
        auto const magnitude = composed_down ? -slot(sstep) : slot(sstep);
        auto const bound     = descending ? (upper - magnitude) : upper;
        auto const clamp     = descending       ? ((stop < bound) ? bound : stop)
                               : (stop > bound) ? upper
                                                : stop;

        return kwk::slicer {start, clamp, sstep};
      }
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
      return get<I>(static_cast<parent&&>(KWK_FWD(self)));
    }

    template<typename CharT, typename Traits>
    friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                         slicer const& s) noexcept
    {
      return os << s.start() << ':' << s.stop() << ':' << s.step();
    }
  };

  template<typename B, typename E, typename S> slicer(B, E, S) -> slicer<B, E, S>;

  template<typename B, typename S>
  slicer(B, kwk::wildcard_t const&, S) -> slicer<B, decltype(kwk::end), S>;
  template<typename B, typename E>
  slicer(B, E, kwk::wildcard_t const&) -> slicer<B, E, constant<1>>;
  template<typename E, typename S>
  slicer(kwk::wildcard_t const&, E, S) -> slicer<constant<0>, E, S>;

  template<typename B>
  slicer(B, kwk::wildcard_t const&, kwk::wildcard_t const&)
      -> slicer<B, decltype(kwk::end), constant<1>>;
  template<typename E>
  slicer(kwk::wildcard_t const&, E, kwk::wildcard_t const&) -> slicer<constant<0>, E, constant<1>>;
  template<typename S>
  slicer(kwk::wildcard_t const&, kwk::wildcard_t const&, S)
      -> slicer<constant<0>, decltype(kwk::end), S>;

  slicer(kwk::wildcard_t const&, kwk::wildcard_t const&, kwk::wildcard_t const&)
      -> slicer<constant<0>, decltype(kwk::end), constant<1>>;

  namespace __
  {
    // Whether a slicer's TYPE is the whole-group spelling : start `fixed<0>`, stop `kwk::end`,
    // step `fixed<1>` — the type of the `kwk::_` wildcard. A nested (product) axis is selected
    // as ONE block, so this is the only selection legal over it. It is a TYPE test rather than
    // a value check because the slicing path is noexcept : a runtime rejection could not report
    // through a `noexcept` boundary, and a value-dynamic slicer could be neither admitted (it
    // might select a partial run) nor refused with a message — so only the exact whole-group
    // type is admitted, and anything else is a compile-time rejection at `slice_extent`'s gate.
    template<typename S> struct whole_group : std::false_type
    {
    };
    template<typename B, typename E, typename S>
    struct whole_group<slicer<B, E, S>>
        : std::bool_constant<std::is_same_v<B, constant<0>> &&
                             std::is_same_v<std::remove_cv_t<E>, std::remove_cv_t<decltype(end)>> &&
                             std::is_same_v<S, constant<1>>>
    {
    };
    template<typename S> inline constexpr bool whole_group_v = whole_group<S>::value;

    // The origin of one dimension : the slicer's start along a flat axis, or a zero mirror of a
    // nested (product) axis selected as a whole group — the mirror's own nesting pairs
    // leaf-for-leaf with the nested stride under `positioned_dot`'s flattening.
    template<typename Dim, typename B, typename E, typename S>
    constexpr auto origin_leaf(Dim const& dim, slicer<B, E, S> const& slc)
    {
      if constexpr(kumi::concepts::product_type<Dim>) return kumi::map([](auto) { return 0; }, dim);
      else return handle(slc.start(), dim, fixed<0>);
    }
  }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief Builds a `kwk::slicer` from a type

    A `slicer` is returned as-is; an integral value selects the single element at that index;
    an `extremum` (e.g. `kwk::end`) keeps its offset/ratio; the `kwk::_` wildcard selects the
    whole range.

    @param s the value to convert.
    @return the `kwk::slicer` describing `s`.
  **/
  //====================================================================================================================
  template<typename B, typename E, typename S>
  KWK_ABI constexpr auto to_slicer(slicer<B, E, S> const& s) noexcept
  {
    return s;
  }

  template<typename T>
    requires(kwk::concepts::integral_arithmetic_value<T> && !is_wildcard_v<T>)
  constexpr auto to_slicer(T const& t) noexcept
  {
    return slicer {t, t + fixed<1>, fixed<1>};
  }

  constexpr auto to_slicer(kwk::concepts::extremum auto const& t) noexcept
  {
    return slicer {t.offset(), t.ratio(), fixed<1>};
  }

  template<typename T>
  constexpr auto to_slicer(T const&) noexcept
    requires(is_wildcard_v<std::remove_cvref_t<T>>)
  {
    return slicer {fixed<0>, kwk::end, fixed<1>};
  }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief The number of indices a slicer selects along dimension `dim`

    The sliced extent : the ceil-division of the selected range by the step (for a non-negative
    step), evaluated at compile time whenever the slicer's bounds are static.

    @param dim the (integral or nested) dimension descriptor.
    @param slc the slicer.
    @return the number of selected indices.
  **/
  //====================================================================================================================
  template<typename B, typename E, typename S>
  constexpr auto slice_extent(auto dim, slicer<B, E, S> const& slc)
  {
    // A nested (product) dim is ONE block : the whole-group selection (the only legal one —
    // `__::whole_group_v`) passes the extent back as the nested shape itself, anything else is
    // a compile-time rejection : the slicing path is noexcept, so a partial run over a nested
    // axis cannot report at runtime and is refused at this gate instead. The flat arithmetic
    // below must be the discarded ELSE branch : it names nested arithmetic (an `extremum`
    // applied to a nested extent) that only compiles over an integral dim.
    if constexpr(kumi::concepts::product_type<std::remove_cvref_t<decltype(dim)>>)
    {
      static_assert(__::whole_group_v<slicer<B, E, S>>,
                    "[KWK] - a nested (product) axis is selected as a whole group : use the "
                    "wildcard spelling (kwk::slicer {kwk::_, kwk::_, kwk::_}) for it, partial "
                    "nested slicing is not supported");
      return dim;
    }
    else
    {
      auto eval = [ & ]<typename Len, typename Step>(Len l, Step st)
      {
        if constexpr(concepts::static_constant<Len> && concepts::static_constant<Step>)
        {
          // Read the compile-time values through the constants' conversion operators (never
          // `.value`) so `fixed<...>` is fed from a constant expression without touching the static
          // members.
          auto const lv = static_cast<typename Len::value_type>(l);
          auto const sv = static_cast<typename Step::value_type>(st);
          return fixed<__::ceil_div(lv, sv)>;
        }
        else return __::ceil_div(l, st);
      };

      auto b = __::handle(slc.start(), dim, fixed<0>);
      auto e = __::handle(slc.stop(), dim, dim);
      auto s = __::handle(slc.step(), dim, fixed<1>);

      return (s >= 0) ? eval(e - b, s) : eval(b + 1_c, s);
    }
  }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief The stride of a dimension sliced by `slc`

    The dimension's stride multiplied by the slicer's step (unchanged for a wildcard step).

    @param strd the dimension's stride.
    @param slc the slicer.
    @return the stride of the sliced dimension.
  **/
  //====================================================================================================================
  template<typename B, typename E, typename S>
  constexpr auto slice_stride(auto strd, slicer<B, E, S> const& slc)
  {
    // A nested (product) stride belongs to a whole-group axis : it passes through unmultiplied.
    if constexpr(kumi::concepts::product_type<std::remove_cvref_t<decltype(strd)>>) return strd;
    else if constexpr(is_wildcard_v<std::remove_cvref_t<S>>) return strd;
    else return slc.step() * strd;
  }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief The element offsets of a sliced sub-view, one per dimension

    The position each slicer starts at along its dimension — the offset to re-point the
    sub-view's storage onto the sliced region.

    @tparam Shape the shape type.
    @tparam S the slicer types, one per dimension.
    @param s the shape.
    @param sl the slicers.
    @return a tuple of per-dimension start positions.
  **/
  //====================================================================================================================
  template<kwk::concepts::shape Shape, concepts::slicer... S>
  constexpr auto origin(Shape&& s, kumi::tuple<S...> const& sl) noexcept
    requires(kumi::size_v<Shape> == sizeof...(S))
  {
    return kumi::apply(
        [](auto&&... elts)
        { return kumi::tuple {__::origin_leaf(get<0>(KWK_FWD(elts)), get<1>(KWK_FWD(elts)))...}; },
        kumi::zip(s, sl));
  }

  template<kwk::concepts::shape Shape, concepts::slicer... S>
  constexpr auto origin(Shape&& shp, S const&... sl) noexcept
    requires(kumi::size_v<Shape> == sizeof...(S))
  {
    return origin(shp, kumi::make_tuple(to_slicer(sl)...));
  }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief The single index `i`

    @param i the index to select.
    @return the slicer selecting only `i`.
  **/
  //====================================================================================================================
  constexpr auto at(std::integral auto i) { return kwk::slicer {i, i + 1, fixed<1>}; }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief Every `s`-th index from the start

    @param s the step between selected indices.
    @return the slicer selecting every `s`-th index.
  **/
  //====================================================================================================================
  constexpr auto every(std::integral auto s) { return kwk::slicer {fixed<0>, kwk::end, s}; }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief The first `i` indices (0 to i)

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

#if !defined(KWK_DOXYGEN_INVOKED)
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
  // Catch errors and make diagnostics clearer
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
                  "[KWK] - Start must either model kwk::concepts::arithmetic_integral_value or "
                  "kwk::concepts::extremum");
    static_assert(valid_stop,
                  "[KWK] - Stop must either model kwk::concepts::arithmetic_integral_value or "
                  "kwk::concepts::extremum");
    static_assert(valid_step, "[KWK] - Step must model kwk::concepts::arithmetic_integral_value");
  };
}
#endif
