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
#include <kiwaku/traits/stage_traits.hpp>

#include <kumi/kumi.hpp>

#include <concepts>
#include <cstddef>
#include <type_traits>
#include <utility>

namespace kwk
{
  namespace __
  {
    // A callable that maps a flat index to a value, with a CARRIED origin offset : every read is
    // re-based to `offset + index` in the parent's flat domain. A sub-view of a function-backed
    // space has no storage pointer to re-point, so the slice shift rides the callable as a value
    // — the one re-pointing a function-backed space has. The offset is a `position_type` fact (the
    // flat element domain), so the sum widens past the (32-bit) size domain before the call.
    template<typename C> struct offset_callable : private C
    {
      // The value type is derived against the flat index the read path actually hands the
      // callable (a `position_type`) — the argument the terminal is invoked with, so a
      // type-sensitive callable pins the same type here and at the read.
      using value_type = std::remove_cvref_t<std::invoke_result_t<C&, kwk::config::position_type>>;

      constexpr offset_callable(C c, kwk::config::position_type off)
          : C(std::move(c))
          , offset_(off)
      {
      }

      template<std::integral Index>
      constexpr value_type operator()(Index index) const
          noexcept(noexcept(std::declval<C const&>()(std::declval<kwk::config::position_type>())))
      {
        return static_cast<C const&>(*this)(static_cast<kwk::config::position_type>(index) +
                                            offset_);
      }

      kwk::config::position_type offset_;
    };

    template<typename C> struct callable_option;

    struct callable_id : kumi::identifier<callable_id>
    {
      // `kwk::callable = f` is the bag setting that marks a function-backed space : the option
      // below is built exactly here, stored in the option bag, and packed verbatim into the
      // collection as its value-sink terminal (or as `offset_callable` after a slice). The
      // `kwk::generator` factory is the canonical spelling for the same space.
      template<typename C> constexpr auto operator=(C const& c) const noexcept
      {
        return callable_option<C> {c};
      }

      friend constexpr auto to_str(callable_id) { return kumi::str {"Callable"}; }
    };

    //====================================================================================================================
    // callable_option<C> : the single function-backed representation — both a settings option and
    // the collection's value sink, in one type built by `kwk::callable = f`.
    //
    //   • As a settings option it is stored in the option bag (identifier/label protocol below).
    //   • Packed into the collection, it is the value sink : the read path reaches the packed
    //     callable through `generator()` and invokes it with the resolved flat index instead of
    //     reading storage (`is_generator_v` opts in).
    //
    // The callable `C` is stored BY VALUE as a private base — a stateful / capturing callable works
    // (no stateless-non-type-parameter requirement), and a stateless one collapses via the
    // empty-base optimization. Its element type is deduced once here (`value_type`), so the builder
    // never recomputes a separate value type.
    //====================================================================================================================
    template<typename C> struct callable_option : private C
    {
      using element_type    = C;
      using type            = callable_option<C>;
      using identifier_type = callable_id;
      using label_type      = kumi::str;

      // The value type is THE single source of truth, derived from the callable's return type when
      // handed the resolved flat index (a `position_type` — the argument the read path invokes
      // with, so a type-sensitive callable pins the same type here and at the read). Consumers
      // (kind deduction, the collection read) read it here; there is no parallel
      // `generator_value_t`/`kind_of_generator` chain to stay in lock-step.
      using value_type = std::remove_cvref_t<std::invoke_result_t<C&, kwk::config::position_type>>;

      constexpr callable_option() = default;

      constexpr callable_option(C c)
          : C(std::move(c))
      {
      }

      // ── settings-option protocol ──
      constexpr auto              operator()(identifier_type) const { return *this; }

      static constexpr label_type label() { return kumi::str {"Callable"}; }

      // The packed callable, reached by the collection's `->generator()` surface (the callable
      // option rides the bag verbatim, so the collection exposes the callable itself). Copied out
      // to keep `t->generator()` a value-yielding accessor (matching the historical contract
      // `t->generator()` :: callable).
      constexpr auto              generator() const -> C { return static_cast<C const&>(*this); }

      template<typename CharT, typename Traits>
      friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                           callable_option const&) noexcept
      {
        return os << "Callable: " << kumi::_::typer<C>();
      }
    };
  }

  // Generator detection : the function-backed value terminal a collection packs (the
  // `callable_option` from `kwk::callable = f` / the `kwk::generator` factory, or the
  // `offset_callable` a sliced sub-view re-wraps it in). Opts in alongside its definition.
  template<typename C> inline constexpr bool is_generator_v<__::callable_option<C>> = true;
  template<typename C> inline constexpr bool is_generator_v<__::offset_callable<C>> = true;

  //================================================================================================
  /**
    @ingroup settings
    @brief Callable setting for kwk::table and kwk::view

    A `kwk::callable = f` replaces storage with a callable `f` mapping a flat index to a value :
    the resulting collection never allocates memory and computes every read on the fly. It is the
    natural backend for functionally-defined spaces (ramps, constants, procedural data). The
    option is packed into the collection itself as its value sink — the packed callable, reached
    through `->generator()`, terminates every read. The `kwk::generator` factory is the canonical
    spelling for the same function-backed space.

    ## Example:
    @include doc/generator.cpp
  **/
  //================================================================================================
  inline constexpr __::callable_id           callable {};
} // namespace kwk
