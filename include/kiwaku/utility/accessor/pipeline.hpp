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
#include <kiwaku/concepts/value.hpp>
#include <kiwaku/detail/detail.hpp>
#include <kiwaku/detail/product_type.hpp>
#include <kiwaku/traits/stage_traits.hpp>
#include <kiwaku/utility/accessor/boundaries/extensions.hpp>
#include <kiwaku/utility/accessor/boundaries/window.hpp>
#include <kiwaku/utility/accessor/recursion.hpp>
#include <kiwaku/utility/modifiers/slicer.hpp>

#include <kumi/kumi.hpp>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace kwk
{
  namespace __
  {
    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_accessor
      @brief The base index that a pipeline subtracts from each coordinate

      A base known at compile time is a template argument and takes no storage, and a base written
      `kwk::_` is stored at run time. A pipeline without a base index has the empty `base_t<>`,
      whose base is 0. The functions of the pipeline read the first base alone and apply it to
      every axis.

      @tparam Ns the base of each flat axis, or a single base.
    **/
    //==================================================================================================================
    template<concepts::deep_extent auto... Ns> struct base_t : __::as_sequence_t<Ns...>
    {
      using storage_type = __::as_sequence_t<Ns...>;

      constexpr base_t() = default;

      // Value constructor : the bases must match the structure of `Ns` (static equals its NTTP,
      // dynamic stored).
      template<concepts::extent... S>
        requires(sizeof...(S) == sizeof...(Ns) &&
                 storage_type::template follow_mapping<kumi::tuple<S...>>())
      constexpr base_t(S... s)
          : storage_type {s...}
      {
      }

      // The base view for the kumi algorithms : base_t has no tuple_size (a derived type).
      constexpr storage_type const& self() const { return static_cast<storage_type const&>(*this); }
    };

    // The base_t carrier test : stages are split from the base on it.
    template<typename B> struct is_base : std::false_type
    {
    };
    template<concepts::deep_extent auto... Ns> struct is_base<base_t<Ns...>> : std::true_type
    {
    };
    template<typename B> inline constexpr bool is_base_v = is_base<std::remove_cvref_t<B>>::value;

    // The base dotted with the flattened stride, widened to the element-count domain : the constant
    // the affine sink absorbs, so a shifted origin needs no per-leaf subtraction at index time.
    template<typename Base, typename Stride>
    constexpr auto base_offset(Base const& b, Stride const& stride)
    {
      auto const stride_sum =
          kumi::sum(kumi::map([](auto e) { return static_cast<kwk::config::position_type>(e); },
                              kumi::to_tuple(kumi::flatten_all(stride))),
                    kwk::config::position_type {0});
      return static_cast<kwk::config::position_type>(get<0>(b.self())) * stride_sum;
    }

    // Subtract the (uniform) base extent from every index leaf : the non-foldable chains' per-leaf
    // shift.
    template<typename P, typename Base> constexpr auto apply_base(P&& p, Base const& b)
    {
      auto const base = static_cast<kwk::config::index_type>(get<0>(b.self()));
      return __::map_position(KIWAKU_FWD(p),
                              [ base ](auto&& t)
                              { return static_cast<kwk::config::index_type>(t) - base; });
    }
  }

  template<typename... Stages> struct pipeline;

  namespace __
  {
    // Chain detection for `operator|` : a stage is a bare value, a pipeline a whole chain.
    template<typename T> struct is_pipeline : std::false_type
    {
    };
    template<typename... S> struct is_pipeline<kwk::pipeline<S...>> : std::true_type
    {
    };
    template<typename T>
    inline constexpr bool is_pipeline_v = is_pipeline<std::remove_cvref_t<T>>::value;

    // A composition operand's base : the pipeline's own, empty for a bare stage — inherited from
    // the left operand.
    template<typename T> struct pipe_base
    {
      using type = base_t<>;
    };
    template<typename... S> struct pipe_base<kwk::pipeline<S...>>
    {
      using type = kwk::pipeline<S...>::base_type;
    };
    template<typename T> using pipe_base_t = typename pipe_base<std::remove_cvref_t<T>>::type;

    template<typename... Stages> struct stage_storage
    {
    private:
      kumi::tuple<Stages...> values;

    public:
      constexpr stage_storage() = default;
      constexpr stage_storage(Stages... s) noexcept((std::is_nothrow_move_constructible_v<Stages> &&
                                                     ...))
          : values {static_cast<Stages&&>(s)...}
      {
      }

      [[nodiscard]] constexpr kumi::tuple<Stages...> const& stages() const noexcept
      {
        return values;
      }
    };

    template<typename... Stages>
      requires((std::is_empty_v<Stages> && std::is_default_constructible_v<Stages>) && ...)
    struct stage_storage<Stages...>
    {
    private:
      static constexpr kumi::tuple<Stages...> values {};

    public:
      constexpr stage_storage() = default;
      constexpr stage_storage(Stages...) noexcept {}

      [[nodiscard]] constexpr kumi::tuple<Stages...> const& stages() const noexcept
      {
        return values;
      }
    };
  }

  //====================================================================================================================
  /**
    @class pipeline
    @ingroup accessor
    @brief The positional access pipeline : a coordinate flows through stages into one sink.

    Mandates : at least one stage ; base last, one terminal sink, one leading continuous stage.

    @tparam Stages the stage types of the chain, left to right, a trailing base carrier last.

    ## Example:
    @include doc/boundary.cpp
  **/
  //====================================================================================================================
  template<typename... Stages>
  struct KIWAKU_STRUCT_ABI pipeline
      : private __::self_property<pipeline<Stages...>, __::accessor_id>
      , __::stage_storage<Stages...>
  {
    // The `layout` self-value protocol : a sub-view carries the parent's chain verbatim.
    using type = pipeline;
    using identifier_type =
        typename __::self_property<pipeline<Stages...>, __::accessor_id>::identifier_type;
    using label_type = typename __::self_property<pipeline<Stages...>, __::accessor_id>::label_type;
    using element_type =
        typename __::self_property<pipeline<Stages...>, __::accessor_id>::element_type;
    using __::self_property<pipeline<Stages...>, __::accessor_id>::label;
    using __::self_property<pipeline<Stages...>, __::accessor_id>::operator();

    // ── the base property ──
    // The trailing carrier : a frame property, not a stage (`run` skips, composition re-attaches).
    static_assert(sizeof...(Stages) != 0, "[KIWAKU] - a pipeline carries at least one stage");
    using last_pack_t = kumi::element_t<sizeof...(Stages) - 1, kumi::tuple<Stages...>>;
    static constexpr std::size_t base_count = ((__::is_base_v<Stages> ? 1 : 0) + ... + 0);
    static_assert(
        base_count <= 1,
        "[KIWAKU] - a pipeline carries at most one base carrier (the last chain element)");
    static_assert(base_count == 0 || __::is_base_v<last_pack_t>,
                  "[KIWAKU] - the base carrier is the LAST element of the pipeline's chain");
    static constexpr bool has_base = __::is_base_v<last_pack_t>;
    // The empty carrier is never a chain element : the 0-based default carries no carrier.
    static_assert(!has_base || !std::is_same_v<last_pack_t, __::base_t<>>,
                  "[KIWAKU] - an empty base carrier is not a chain element : the 0-based default "
                  "carries no carrier");
    using base_type = std::conditional_t<has_base, last_pack_t, __::base_t<>>;

    // The core : the stages minus the trailing base carrier (the base is a property, not a stage).
    static constexpr std::size_t core_size = sizeof...(Stages) - (has_base ? 1 : 0);
    static_assert(core_size != 0,
                  "[KIWAKU] - a pipeline needs at least one stage : a base carrier is a property, "
                  "not a stage");

    // ── composition facts ──
    // The role counts over the whole pack : the base carrier is role-neutral.
    static constexpr std::size_t continuous_count =
        ((kwk::is_continuous_v<Stages> ? 1 : 0) + ... + 0);
    static constexpr std::size_t sink_count = ((kwk::is_traversal_v<Stages> ? 1 : 0) + ... + 0);

    using last_stage_t                    = kumi::element_t<core_size - 1, kumi::tuple<Stages...>>;

    // Sink rules : at most one, terminal (a sinkless chain stays composable until the builder
    // terminates it) ; the continuous stages form a front-gate prefix.
    static constexpr bool sink_is_last    = sink_count != 0 && kwk::is_traversal_v<last_stage_t>;
    //! Whether the sink reads the shape in place of the stride, as a space-filling curve does.
    static constexpr bool parametric_sink = kwk::is_parametric_v<last_stage_t>;
    // Base fold paths : a sole affine sink folds the base into its constant (one dot, a scalar
    // subtraction); any other chain applies it per leaf to the first physical-coordinate stage.
    static constexpr bool affine_sink =
        kwk::is_traversal_v<last_stage_t> && !kwk::is_parametric_v<last_stage_t>;
    static constexpr bool base_foldable     = has_base && affine_sink && core_size == 1;
    static constexpr bool continuous_prefix = []()
    {
      bool ok    = true;
      bool front = true;
      auto visit = [ & ](bool is_continuous)
      {
        if(!is_continuous) front = false;
        else if(!front) ok = false;
      };
      (void(visit(kwk::is_continuous_v<Stages>)), ...);
      return ok;
    }();
    static_assert(
        sink_count <= 1,
        "[KIWAKU] - a pipeline holds at most one sink (kwk::affine or a parametric sink)");
    static_assert(sink_count == 0 || sink_is_last,
                  "[KIWAKU] - the sink is the pipeline's terminal stage : nothing may follow it");
    static_assert(
        continuous_prefix,
        "[KIWAKU] - the continuous quantizer is the front gate : only the leading stage may "
        "be continuous");
    static_assert(continuous_count <= 1,
                  "[KIWAKU] - at most one continuous stage (kwk::floor / kwk::ceil / kwk::round / "
                  "kwk::nearest or a continuous_t carrier) may sit in a pipeline");

    // ── the chain ──
    // The stage values left to right (values, not types : a `halo` keeps its rule).
    using __::stage_storage<Stages...>::stages;

    constexpr pipeline() = default;
    constexpr pipeline(Stages... s) noexcept((std::is_nothrow_move_constructible_v<Stages> && ...))
        : __::stage_storage<Stages...> {static_cast<Stages&&>(s)...}
    {
    }

    // ── the base property ──
    // The (logical) index origin : the trailing carrier's value, or the empty 0-based base.
    [[nodiscard]] constexpr base_type const& base() const
    {
      if constexpr(has_base) return kumi::back(stages());
      else
      {
        static constexpr base_type empty {};
        return empty;
      }
    }

    // The base origin as one signed 64-bit number, 0 for the default : the `indexes` / `domain`
    // anchor.
    [[nodiscard]] constexpr std::int64_t base_origin() const
    {
      if constexpr(has_base) return static_cast<std::int64_t>(get<0>(base().self()));
      else return std::int64_t {0};
    }

    //================================================================================================================
    /**
      @brief The property accessor : returns the pipeline's own sub-object.

      @tparam Self the pipeline's own type (value, lvalue or rvalue reference).
      @param self the pipeline to expose.
      @return the pipeline itself, forwarded with the value category of `self`.
    **/
    //================================================================================================================
    template<typename Self> constexpr decltype(auto) accessor(this Self&& self) noexcept
    {
      using self_t = __::copy_cvref_t<Self, pipeline>;
      return kwk::__::forward_like<Self>(static_cast<self_t&>(self));
    }

    //================================================================================================================
    /**
      @brief Whether the pipeline accepts floating positions

      True when its first stage is continuous. Without one, a floating position does not compile.
    **/
    //================================================================================================================
    static constexpr bool continuous = continuous_count != 0;

    //================================================================================================================
    /**
      @brief Resolve a logical position to a flat element offset.

      Folds the stages left to right ; the base applies before the sink — folded into the affine
      constant when the sole stage is that sink, per leaf otherwise.

      @tparam Position the position type.
      @tparam Shape the shape the coordinate-coordinate stages run against.
      @tparam Stride the stride the affine sink runs against.
      @param pos the logical position to resolve.
      @param shape the shape.
      @param stride the stride.
      @return the flat element offset of `pos`.
    **/
    //================================================================================================================
    template<typename Position, typename Shape, typename Stride>
      requires(continuous || __::integral_position<std::remove_cvref_t<Position>>)
    constexpr kwk::config::position_type
    resolve(Position&& pos, Shape const& shape, Stride const& stride) const
    {
      if constexpr(base_foldable)
      {
        // Case A : `positioned_dot(pos, stride) - base_offset` — the base absorbed in the sink's
        // constant.
        return static_cast<kwk::config::position_type>(
            kwk::__::positioned_dot(KIWAKU_FWD(pos), stride) - __::base_offset(base(), stride));
      }
      else
      {
        auto const& sink  = kumi::get<core_size - 1>(stages());
        auto const  place = locate(KIWAKU_FWD(pos), shape);
        if constexpr(parametric_sink)
          return static_cast<kwk::config::position_type>(sink(place, shape));
        else return static_cast<kwk::config::position_type>(sink(place, stride));
      }
    }

    //================================================================================================================
    /**
      @brief The flat element offset of a position of the global space, along the curve of the sink

      @param place the 0-based coordinates of the element in the global space.
      @param extents the shape the curve covers.
      @return the flat element offset of `place`.
    **/
    //================================================================================================================
    template<typename Place, typename Extents>
      requires(parametric_sink)
    constexpr kwk::config::position_type curve(Place const& place, Extents const& extents) const
    {
      return static_cast<kwk::config::position_type>(
          kumi::get<core_size - 1>(stages())(place, extents));
    }

    //================================================================================================================
    /**
      @brief The physical position of a logical one, which the sink receives

      Folds the stages before the sink left to right, the base applied before the first stage past
      the front gate.

      @tparam Position the position type.
      @tparam Shape the shape the stages run against.
      @param pos the logical position to locate.
      @param shape the shape.
      @return the 0-based coordinates of `pos` in the region.
    **/
    //================================================================================================================
    template<typename Position, typename Shape>
      requires(continuous || __::integral_position<std::remove_cvref_t<Position>>)
    constexpr auto locate(Position&& pos, Shape const& shape) const
    {
      return run<0>(KIWAKU_FWD(pos), shape);
    }

  private:
    template<std::size_t I, typename Shape, std::size_t... D>
    static constexpr bool stage_nothrow(std::index_sequence<D...>)
    {
      using stage_t = kumi::element_t<I, kumi::tuple<Stages...>>;
      using leaf_t =
          __::conditional_t<kwk::is_continuous_v<stage_t>, double, kwk::config::index_type>;
      return std::is_nothrow_invocable_v<
          stage_t const&,
          kumi::tuple<__::conditional_t<(D < sizeof...(D)), leaf_t, void>...>,
          Shape const&>;
    }

  public:
    // Whether the stages before the sink are nothrow on a flat position over the flat `Shape`.
    template<typename Shape>
    static constexpr bool stages_nothrow = []<std::size_t... I>(std::index_sequence<I...>)
    {
      return (... && pipeline::template stage_nothrow<I, Shape>(
                         std::make_index_sequence<kumi::size_v<Shape>> {}));
    }(std::make_index_sequence<core_size - sink_count> {});

  private:
    // Fold left to right up to the sink. The base applies at stage `continuous_count`, after the
    // front gate.
    template<std::size_t I, bool Based = !has_base, typename Position, typename Shape>
    constexpr auto run(Position&& pos, Shape const& shape) const
    {
      if constexpr(!Based && I == continuous_count)
        return run<I, true>(__::apply_base(KIWAKU_FWD(pos), base()), shape);
      else if constexpr(I == core_size - sink_count) return KIWAKU_FWD(pos);
      else
      {
        auto at = kumi::get<I>(stages())(KIWAKU_FWD(pos), shape);
        static_assert(__::integral_position<decltype(at)>,
                      "[KIWAKU] - a stage before the sink returns integral coordinates");
        return run<I + 1, Based>(std::move(at), shape);
      }
    }

  public:
    //================================================================================================================
    /**
      @brief The domain window of the pipeline.

      The identity region `{ base, box }` the whole pipeline maps to itself : the innermost
      boundary's window (or the plain extent `[0, E)`) translated by the base.

      @tparam Shape the shape the domain is reported over.
      @param shape the shape.
      @return the `kwk::window` of the pipeline's identity region.
    **/
    //================================================================================================================
    template<kwk::concepts::shape Shape> constexpr auto domain(Shape const& shape) const
    {
      return base_translated(stage_domain<sizeof...(Stages) - 1>(shape));
    }

    //================================================================================================================
    /**
      @brief The enumerable index range of one dimension.

      The box of the domain window, enumerated from its lower corner : a base-1 space enumerates
      `[1, E + 1)`, and a halo of width `N` `[-N, E + N)`.

      @tparam Dim the (integral) dimension descriptor.
      @tparam Shape the shape the domain is reported over.
      @param dim the dimension.
      @param shape the shape.
      @return the `kwk::slicer` enumerating `dim`'s logical indices.
    **/
    //================================================================================================================
    template<typename Dim, typename Shape>
    constexpr auto indexes(Dim dim, Shape const& shape) const
      requires std::integral<Dim>
    {
      // The enumeration runs in the signed 64-bit domain : a base-anchored stop can sit one past
      // the index domain.
      auto const at_dim = [ dim ](auto const& values)
      {
        std::int64_t found = 0;
        kumi::for_each_index(
            [ & ](auto const& idx, auto const& v)
            {
              if(static_cast<kwk::config::size_type>(idx) ==
                 static_cast<kwk::config::size_type>(dim))
                found = static_cast<std::int64_t>(v);
            },
            kumi::flatten_all(values));
        return found;
      };
      auto const dom   = domain(shape);
      auto const start = at_dim(kumi::to_tuple(dom.base));
      return kwk::slicer {start, start + at_dim(dom.box.shape()), kwk::fixed<1>};
    }

  private:
    // The innermost boundary's window wins : read off the stage value (its runtime parameters).
    template<std::size_t I, typename Shape> constexpr auto stage_domain(Shape const& shape) const
    {
      using stage_t = kumi::element_t<I, kumi::tuple<Stages...>>;
      if constexpr(kwk::is_boundary_v<stage_t>) return kumi::get<I>(stages()).domain(shape);
      else if constexpr(I == 0)
        return __::identity_window(
            shape,
            [](auto) { return kwk::config::index_type {0}; },
            [](auto e) { return static_cast<kwk::config::index_type>(e); });
      else return stage_domain<I - 1>(shape);
    }

    // The base origin translated into the domain : the whole pipeline (base included) maps a
    // coordinate to itself, so the chain's window is shifted by the base.
    template<typename W> constexpr auto base_translated(W w) const
    {
      if constexpr(has_base)
      {
        auto const b  = base_origin();
        auto const wb = __::map_position(
            kumi::to_tuple(w.base), [ b ](auto&& x) { return static_cast<std::int64_t>(x) + b; });
        return kwk::window {wb, w.box};
      }
      else return w;
    }
  };

  // The trailing base carrier argument (at most one, last) deduces with the stage values :
  // `pipeline {affine, base_t<1>{}}` yields `pipeline<affine_t, base_t<1>>`.
  template<typename... Stages> pipeline(Stages&&...) -> pipeline<std::remove_cvref_t<Stages>...>;

  namespace __
  {
    // Split an `operator|` operand into a tuple of stage values, the composed pipe minus its base
    // carrier (a frame property, re-attached by the composition).
    template<typename T> constexpr auto to_core_tuple(T const& t)
    {
      if constexpr(kwk::__::is_pipeline_v<T>)
      {
        // The core prefix, the trailing carrier stripped : the full-range extract (the
        // baseless case) yields the stage tuple unchanged.
        using p_t = std::remove_cvref_t<T>;
        return kumi::extract(t.stages(), kumi::index<0>, kumi::index<p_t::core_size>);
      }
      else return kumi::tuple {t};
    }
  }

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Composes two stages (or whole pipelines) with `|`, in std::ranges style.

    Chains concatenate, the composed base is the left operand's ; defined in `kwk::__` (ADL finds
    it for bare operands), re-exported in `kwk`.
  **/
  //====================================================================================================================
  namespace __
  {
    template<typename L, typename R> constexpr auto operator|(L const& lhs, R const& rhs)
    {
      using base_type  = __::pipe_base_t<L>;
      auto const chain = kumi::cat(__::to_core_tuple(lhs), __::to_core_tuple(rhs));
      return kumi::apply(
          [ & ](auto&&... s)
          {
            if constexpr(!std::is_same_v<base_type, base_t<>>)
            {
              // The composed base is the left operand's, re-attached as the chain's last
              // element (the frame property of the composed chain's entry domain).
              auto const base = base_type {kumi::back(lhs.stages())};
              return kwk::pipeline<std::remove_cvref_t<decltype(s)>..., base_type>(KIWAKU_FWD(s)...,
                                                                                   base);
            }
            else return kwk::pipeline<std::remove_cvref_t<decltype(s)>...>(KIWAKU_FWD(s)...);
          },
          chain);
    }
  }

  using kwk::__::operator|;
} // namespace kwk
