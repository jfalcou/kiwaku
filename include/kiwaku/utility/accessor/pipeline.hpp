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
#include <kiwaku/utility/accessor/base.hpp>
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
      @brief Returns the dot product of the bases and a stride's flat steps

      `kwk::pipeline::resolve` subtracts this value from the dot product of a position and the
      stride when the chain contains only a base index and the affine sink.

      @param b the `kwk::__::base_t`.
      @param stride the stride.
      @return the dot product, of type `kwk::config::position_type`.

      ## Example:
      @snippet{trimleft} doc/developer/accessor_internals.cpp base_offset
    **/
    //==================================================================================================================
    template<typename Base, typename Stride>
    constexpr auto base_offset(Base const& b, Stride const& stride)
    {
      auto const steps = kumi::to_tuple(kumi::flatten_all(stride));
      auto const bases = b.template origins<kumi::size_v<decltype(steps)>>();
      return kumi::sum(kumi::map(
                           [](auto o, auto s)
                           {
                             return static_cast<kwk::config::position_type>(o) *
                                    static_cast<kwk::config::position_type>(s);
                           },
                           bases,
                           steps),
                       kwk::config::position_type {0});
    }

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_accessor
      @brief Subtracts the bases from the coordinates of a position

      A single base is subtracted from every coordinate, and the result is nested like the
      position. One base per flat axis is subtracted from the coordinate of its axis, and the
      result is a flat `kumi::tuple`.

      @param p the position.
      @param b the `kwk::__::base_t`.
      @return the coordinates, of type `kwk::config::index_type`.

      ## Example:
      @snippet{trimleft} doc/developer/accessor_internals.cpp apply_base
    **/
    //==================================================================================================================
    template<typename P, typename Base> constexpr auto apply_base(P&& p, Base const& b)
    {
      if constexpr(kumi::size_v<std::remove_cvref_t<decltype(b.self())>> == 1)
      {
        auto const base = static_cast<kwk::config::index_type>(get<0>(b.self()));
        return __::map_position(KIWAKU_FWD(p),
                                [ base ](auto&& t)
                                { return static_cast<kwk::config::index_type>(t) - base; });
      }
      else
      {
        auto const flat  = kumi::to_tuple(kumi::flatten_all(KIWAKU_FWD(p)));
        auto const bases = b.template origins<kumi::size_v<decltype(flat)>>();
        return kumi::map([](auto t, auto o) { return static_cast<kwk::config::index_type>(t) - o; },
                         flat,
                         bases);
      }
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

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_accessor
      @brief Whether a type is an operand type of `operator|`

      `pipe_operand_v<T>` is true when `std::remove_cvref_t<T>` is a `kwk::pipeline`, a
      `kwk::__::base_t`, or the return type of `kwk::bounds`. It is also true for a stage marked by
      `kwk::is_continuous_v`, `kwk::is_boundary_v`, or `kwk::is_traversal_v`.

      ## Example:
      @snippet{trimleft} doc/developer/accessor_internals.cpp pipe_operand_v
    **/
    //==================================================================================================================
    template<typename T>
    inline constexpr bool pipe_operand_v =
        kwk::is_continuous_v<T> || kwk::is_boundary_v<T> || kwk::is_traversal_v<T>;

    template<typename... S> inline constexpr bool pipe_operand_v<kwk::pipeline<S...>> = true;

    template<concepts::deep_extent auto... Ns>
    inline constexpr bool                      pipe_operand_v<base_t<Ns...>>      = true;

    template<typename T> inline constexpr bool pipe_operand_v<boundary_option<T>> = true;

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
    @brief The accessor of a collection, a chain of stages that maps a position to a slot

    Collections call `resolve` with the position given to `operator[]` and with their shape and
    stride, and read the element at the returned slot. A slot is an offset in elements from the
    start of the collection's storage. The [builder](@ref kwk_dev_builder) assembles the pipeline
    of each collection with `kwk::__::make_view_accessor`, and `operator|` composes pipelines out
    of stages.

    The [stages](@ref kwk_dev_accessor_contract) are called in the order of the template
    arguments. The last stage is the sink, which returns the slot. Stages that no trait of
    `kiwaku/traits/stage_traits.hpp` marks are called at their place in the chain. If the chain
    has a base index, `kwk::__::base_t` is the last template argument, and the base is subtracted
    after the continuous stage.

    The `static_assert` lines of the class reject chains that have:
    - no stage besides `base_t`.
    - two continuous stages, or a continuous stage after another stage.
    - two sinks, or stages after the sink.
    - two `base_t`, `base_t` before another stage, or the empty `base_t<>`.

    The member `stages()` returns the tuple of the stages, including the `base_t`. If all stages
    are empty and default constructible, the pipeline is an empty class, and the tuple is a
    `static constexpr` member. Otherwise the tuple is stored as a data member, and the pipeline of
    `kwk::affine` and `base_t<kwk::_>` has the size of `kwk::config::size_type`.

    @tparam Stages the stage types, with `base_t` last if the chain has a base index.

    ## Example:
    @snippet{trimleft} doc/developer/accessor_internals.cpp kwk_pipeline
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

    //================================================================================================================
    /**
      @brief Whether the chain has a base index

      The chain has a base index when its last template argument is a `kwk::__::base_t`.
    **/
    //================================================================================================================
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

    //================================================================================================================
    /**
      @brief Whether the sink is parametric, as `kwk::morton` and `kwk::hilbert` are

      `resolve` calls a parametric sink with the shape in place of the stride, and `curve` exists
      for such a pipeline alone. When the member is true, a collection's constraints make
      [partial indices and five other operations](@ref kwk_dev_accessor_parametric) ill-formed.
    **/
    //================================================================================================================
    static constexpr bool parametric_sink = kwk::is_parametric_v<last_stage_t>;
    // Base fold paths : a sole affine sink folds the base into its constant (one dot, a scalar
    // subtraction); any other chain applies it per leaf to the first physical-coordinate stage.
    static constexpr bool affine_sink =
        kwk::is_traversal_v<last_stage_t> && !kwk::is_parametric_v<last_stage_t>;

    //================================================================================================================
    /**
      @brief Whether the chain contains only a base index and the affine sink

      `resolve` then calls no stage. It computes the dot product of the position and the stride,
      and subtracts the dot product of the bases and the stride steps.
    **/
    //================================================================================================================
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

    //================================================================================================================
    /**
      @brief Returns the `kwk::__::base_t` of the chain, the empty `base_t<>` without a base index
    **/
    //================================================================================================================
    [[nodiscard]] constexpr base_type const& base() const
    {
      if constexpr(has_base) return kumi::back(stages());
      else
      {
        static constexpr base_type empty {};
        return empty;
      }
    }

    //================================================================================================================
    /**
      @brief Returns the base index of each of `N` flat axes, 0 without a base index

      `domain` moves its window by these values. A collection passes the base of an axis to
      `locate` as the index of that axis when a slicer or a partial index leaves it unset.

      @tparam N the number of flat axes.
      @return a `kumi::tuple` of `N` values of type `kwk::config::index_type`.
    **/
    //================================================================================================================
    template<std::size_t N> [[nodiscard]] constexpr auto base_origins() const
    {
      return base().template origins<N>();
    }

    //================================================================================================================
    /**
      @brief Returns the pipeline of an inner view that a partial index of `K` flat axes builds

      The result is the pipeline itself, unless its `kwk::__::base_t` has one base per flat axis.
      The result then has the same stages and the bases of the flat axes past the first `K`.

      @tparam K the number of flat axes that the partial index removes.
      @return a `kwk::pipeline`.
    **/
    //================================================================================================================
    template<std::size_t K> [[nodiscard]] constexpr auto inner() const
    {
      using tail_t = std::remove_cvref_t<decltype(base().template tail<K>())>;
      if constexpr(std::same_as<tail_t, base_type>) return *this;
      else
        return kumi::apply(
            [ & ](auto const&... s)
            {
              return kwk::pipeline<std::remove_cvref_t<decltype(s)>..., tail_t>(
                  s..., base().template tail<K>());
            },
            kumi::extract(stages(), kumi::index<0>, kumi::index<core_size>));
    }

    //================================================================================================================
    /**
      @brief Returns the pipeline itself, with the object's value category

      `c->accessor()` calls this member on the pipeline of a collection `c`, and
      `kwk::accessor_of_t` names the type of its result.
    **/
    //================================================================================================================
    template<typename Self> constexpr decltype(auto) accessor(this Self&& self) noexcept
    {
      using self_t = __::copy_cvref_t<Self, pipeline>;
      return kwk::__::forward_like<Self>(static_cast<self_t&>(self));
    }

    //================================================================================================================
    /**
      @brief Whether the chain contains a continuous stage, which accepts floating coordinates

      Without a continuous stage, `resolve`, `locate`, and a collection's `operator[]` do not
      compile for a position with a floating coordinate. The `operator[]` of a collection with a
      `kwk::finder` still accepts a floating key as its first index.
    **/
    //================================================================================================================
    static constexpr bool continuous = continuous_count != 0;

    //================================================================================================================
    /**
      @brief Returns the slot of a position

      The member calls the sink with the coordinates that `locate` returns and with the stride, or
      with the shape when `parametric_sink` is true. When `base_foldable` is true, it calls no
      stage and computes the slot from the position, the stride, and the base index. A position
      with a floating coordinate compiles only when `continuous` is true.

      @param pos the position, with one coordinate per axis of the shape.
      @param shape the shape, which every stage receives.
      @param stride the stride, which an affine sink receives.
      @return the slot, of type `kwk::config::position_type`.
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
      @brief Maps element coordinates to their slot along the parametric sink's curve

      The member exists when `parametric_sink` is true. A slice whose elements are read along a
      curve calls the member with the element coordinates in the sliced table and with that
      table's extents. The curve is defined over these extents.

      @param place the coordinates of the element in the table, counted from 0.
      @param extents the shape of the table.
      @return the slot, of type `kwk::config::position_type`.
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
      @brief Returns the coordinates that the sink receives for a position

      The member calls each stage before the sink as `stage(position, shape)`, from left to right,
      and subtracts the base index after the continuous stage. A position with a floating-point
      coordinate compiles only when `continuous` is true, and a stage whose result has a
      floating-point coordinate fails a `static_assert`.

      A collection whose elements are records in blocks reads an element from the coordinates that
      the member returns. A slice whose elements are read along a curve passes these coordinates to
      `curve`.

      @param pos the position, with one coordinate per axis of the shape.
      @param shape the shape, which every stage receives.
      @return the coordinates, with the base index subtracted.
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
      @brief Returns the `kwk::window` of the positions that the pipeline accepts

      The window is the `domain` of the chain's last boundary, moved by the base index. When the
      chain has no boundary, the window starts at the base index and has the extents of the
      shape. A stage that is neither a restriction nor an extension has no effect on the window.

      @param shape the shape.
      @return the window, with a first position and a length per axis.
    **/
    //================================================================================================================
    template<kwk::concepts::shape Shape> constexpr auto domain(Shape const& shape) const
    {
      return base_translated(stage_domain<sizeof...(Stages) - 1>(shape));
    }

    //================================================================================================================
    /**
      @brief Returns the `kwk::slicer` over one axis of the `domain` window

      The slicer starts at the first position of the window along the flat axis `dim`, and
      selects as many positions as the window has along that axis, with a step of 1. A base index
      shifts both bounds, and an extension starts the range before 0. For a collection `c`,
      `c->indexes(d)` calls this member with `d` and the shape of `c`, and returns its result.

      @param dim the index of the flat axis.
      @param shape the shape.
      @return the slicer, whose bounds are of type `std::int64_t`.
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
        if constexpr(kumi::size_v<std::remove_cvref_t<decltype(base().self())>> == 1)
        {
          auto const b  = static_cast<std::int64_t>(get<0>(base().self()));
          auto const wb = __::map_position(
              kumi::to_tuple(w.base), [ b ](auto&& x) { return static_cast<std::int64_t>(x) + b; });
          return kwk::window {wb, w.box};
        }
        else
        {
          auto const flat  = kumi::to_tuple(kumi::flatten_all(kumi::to_tuple(w.base)));
          auto const bases = base_origins<kumi::size_v<decltype(flat)>>();
          auto const wb =
              kumi::map([](auto x, auto o)
                        { return static_cast<std::int64_t>(x) + static_cast<std::int64_t>(o); },
                        flat,
                        bases);
          return kwk::window {wb, w.box};
        }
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

  namespace __
  {
    //==================================================================================================================
    /**
      @ingroup accessor
      @brief Composes two stages or pipelines into a `kwk::pipeline`, the stages of `lhs` first

      Each operand has a type for which `kwk::__::pipe_operand_v` is true. The result has the stages
      of `lhs` followed by those of `rhs`, and the base index of `lhs` alone. An operand of another
      type removes the function template from overload resolution, so `4_c | 1` is the built-in `|`
      of two integers.

      The function template is declared in `kwk::__`, with a using-declaration in `kwk`. The
      unit tests build pipelines with it, without the [builder](@ref kwk_dev_builder).

      @param lhs the stages that run first.
      @param rhs the stages that run next.
      @return a pipeline with the stages of both operands.

      ## Example:
      @snippet{trimleft} doc/developer/accessor_internals.cpp operator_pipe
    **/
    //==================================================================================================================
    template<typename L, typename R>
      requires(pipe_operand_v<L> && pipe_operand_v<R>)
    constexpr auto operator|(L const& lhs, R const& rhs)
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
