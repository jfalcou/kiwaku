//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/detail/dependencies.hpp>
#include <kiwaku/detail/type_traits.hpp>

namespace kwk
{
  //====================================================================================================================
  /**
    @class options
    @ingroup settings
    @brief A set of options : a kumi::record of values plus a bitfield of activated flags.

    The bag derives from `Values` and contains no other data. Its constructor takes `kumi::field`
    arguments. When their identifiers are distinct, the deduction guide gives
    `options<Flags, Values>`, with one member of `Values` per option. When two options share an
    identifier, it gives `options<-1, kumi::tuple<Os...>>`, whose `static_assert` fails with the
    message `Duplicate setting in options definition`. `Flags` is 0 in every bag that **KIWAKU**
    builds.

    @tparam Flags an integer representing the activated flags as a bitfield.
    @tparam Values a kumi::record containing the option values.

    ## Example:
    @include doc/options.cpp
  **/
  //====================================================================================================================
  template<int Flags, kumi::concepts::product_type Values> struct options : Values
  {
  private:
    template<typename Self> constexpr auto&& as_values(this Self&& self)
    {
      using base_t = __::copy_cvref_t<Self, Values>;
      return kwk::__::forward_like<Self>(static_cast<base_t&>(self));
    }

    template<typename T> static constexpr bool validate()
    {
      return (Flags & (1 << T::enumerated_value)) != 0;
    }

  public:
    //================================================================================================================
    /**
      @brief Constructs an options object from a list of fields, each a flag or a value.

      @tparam Os the field types.
      @param os the fields, each a flag or a value.
    **/
    //================================================================================================================
    template<kumi::concepts::field... Os>
    constexpr options(Os&&... os)
        : Values(__::as_values(KIWAKU_FWD(os)...))
    {
    }

    //================================================================================================================
    /**
      @brief Inserts the activated flags and the values of the options in an output stream.

      @param os the output stream.
      @param o the options object to print.
    **/
    //================================================================================================================
    template<typename C, typename T>
    friend std::basic_ostream<C, T>& operator<<(std::basic_ostream<C, T>& os,
                                                options const&            o) noexcept
    {
      return os << o.self();
    }

    //================================================================================================================
    /**
      @brief Checks if a flag is activated or if a value is present in the options.

      @tparam T the flag or value identifier to check.
      @return `true` if the flag is activated or if the value is present, `false` otherwise.
    **/
    //================================================================================================================
    template<kumi::concepts::identifier T> static constexpr bool contains(T const&) noexcept
    {
      if constexpr(__::is_enumerated<T>::value) return validate<T>();
      else return kumi::result::contains_t<Values, T> {};
    }

    //================================================================================================================
    /**
      @brief Returns the content of a flag or value in the options.

      For an option written `kw = x`, the lookup finds the value of the option's `kumi::field`. For
      an option that is its own `kumi::field`, the lookup finds the option object itself.

      @tparam Self the options' own type.
      @tparam T the identifier to look up.
      @param self the options object on which the lookup is performed.
      @param kw the identifier to look up.
      @return a `maybe` around the value associated with the identifier if present, or around
              `true` if it is an activated flag, or an empty `maybe<void>` otherwise.
    **/
    //================================================================================================================
    template<typename Self, kumi::concepts::identifier T>
    constexpr decltype(auto) operator[](this Self&& self, T const& kw) noexcept
    {
      if constexpr(std::remove_cvref_t<Self>::contains(T {}))
      {
        if constexpr(__::is_enumerated_v<T>)
          return kwk::__::maybe {kwk::__::forward_like<Self>(validate<T>())};
        else return kwk::__::maybe {kwk::__::forward_like<Self>(self.as_values())[ kw ]};
      }
      else return kwk::__::maybe<void> {};
    }
  };

  template<kumi::concepts::field... Os>
    requires(kumi::concepts::uniquely_named<Os...>)
  options(Os&&...)
      -> options<(__::as_flags<Os> | ... | 0), decltype(__::as_values(std::declval<Os>()...))>;

  //================================================================================================================
  /**
    @brief Returns the content of a flag or value in the options.

    @tparam T the identifier to look up.
    @param opts the option pack to retrieve data from.
    @return `opts[T]`, a `maybe` around the value associated with the identifier if present, or
            around `true` if it is an activated flag, or an empty `maybe<void>` otherwise.
  **/
  //================================================================================================================
  template<kumi::concepts::identifier auto T, int Flags, kumi::concepts::product_type Values>
  [[nodiscard]] constexpr decltype(auto) get(kwk::options<Flags, Values>& opts) noexcept
  {
    return opts[ T ];
  }

  template<kumi::concepts::identifier auto T, int Flags, kumi::concepts::product_type Values>
  [[nodiscard]] constexpr decltype(auto) get(kwk::options<Flags, Values> const& opts) noexcept
  {
    return KIWAKU_FWD(opts)[ T ];
  }

  template<kumi::concepts::identifier auto T, int Flags, kumi::concepts::product_type Values>
  [[nodiscard]] constexpr decltype(auto) get(kwk::options<Flags, Values>&& opts) noexcept
  {
    return static_cast<kwk::options<Flags, Values>&&>(opts)[ T ];
  }

  template<kumi::concepts::identifier auto T, int Flags, kumi::concepts::product_type Values>
  [[nodiscard]] constexpr decltype(auto) get(kwk::options<Flags, Values> const&& opts) noexcept
  {
    return static_cast<kwk::options<Flags, Values> const&&>(opts)[ T ];
  }

  namespace __
  {
    // A bag's (flags, values), read off its `kwk::options<...>` type.
    template<typename O> struct options_parts_of
    {
    };
    template<int F, kumi::concepts::product_type V> struct options_parts_of<kwk::options<F, V>>
    {
      using values               = V;
      static constexpr int flags = F;
    };

    // The winner-lost values, kept head-first : pure identifier comparison via each element's
    // identifier_type.
    template<typename Winner> struct keep_lost
    {
      template<typename... Kept>
      constexpr auto operator()(kumi::record<> const&, kumi::record<Kept...> const& kept) const
      {
        return kept;
      }

      template<typename V, typename... Rest, typename... Kept>
      constexpr auto operator()(kumi::record<V, Rest...> const& rest,
                                kumi::record<Kept...> const&    kept) const
      {
        constexpr bool lost = !kumi::result::contains_t<Winner, typename V::identifier_type> {};
        if constexpr(lost)
          return keep_lost<Winner> {}(kumi::pop_front(rest),
                                      kumi::push_back(kept, kumi::get<0>(rest)));
        else return keep_lost<Winner> {}(kumi::pop_front(rest), kept);
      }
    };

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_builder
      @brief Removes from a bag the options that a list of identifiers names

      The builder calls it to remove `kwk::source` from a call's options before merging them with
      the source's base bag. It also calls it to remove a collection source's stride when the call
      gives another shape and no stride.

      @tparam Ids the identifier classes of the options to remove.
      @param bag the bag.
      @return a bag with the other options, in their order, and with the flags of `bag`.

      ## Example:
      @snippet{trimleft} doc/developer/options_internals.cpp strip_fields
    **/
    //==================================================================================================================
    template<typename... Ids, typename Bag>
    [[nodiscard]] constexpr auto strip_fields(Bag const& bag)
    {
      using parts_t       = options_parts_of<std::remove_cvref_t<Bag>>;
      using values_t      = typename parts_t::values;
      constexpr int flags = parts_t::flags;
      auto const    kept  = __::keep_lost<kumi::tuple<Ids...>> {}(static_cast<values_t const&>(bag),
                                                                  kumi::record<> {});
      using kept_t        = std::remove_cvref_t<decltype(kept)>;
      return kumi::apply_field([](auto const&... f) { return kwk::options<flags, kept_t> {f...}; },
                               kept);
    }
  }

  //================================================================================================================
  /**
    @brief Merges two bags, an option of the right bag replacing the option of the left bag with
           the same identifier

    The result contains the options of `left` whose identifiers are absent from `right`, then
    every option of `right`, each list in its order. Its flags are the bitwise OR of the two bags'
    flags. The builder calls the function to merge a call's options with its source's
    [base bag](@ref kwk_dev_builder_sources). An option given to the call thus replaces any base
    bag option with the same identifier.

    @param left the bag whose options `right` replaces.
    @param right the bag whose options are all kept.
    @return the merged bag.

    ## Example:
    @snippet{trimleft} doc/developer/options_internals.cpp right_merge
  **/
  //================================================================================================================
  template<int AFlags, typename AValues, int BFlags, typename BValues>
  [[nodiscard]] constexpr auto right_merge(kwk::options<AFlags, AValues> const& left,
                                           kwk::options<BFlags, BValues> const& right)
  {
    auto const a      = static_cast<AValues const&>(left);
    auto const b      = static_cast<BValues const&>(right);
    auto const ka     = __::keep_lost<BValues> {}(a, kumi::record<> {});
    auto const merged = kumi::cat(ka, b);
    return kumi::apply_field(
        []<typename... F>(F const&... f)
        { return kwk::options<AFlags | BFlags, std::remove_cvref_t<decltype(merged)>> {f...}; },
        merged);
  }

  //================================================================================================================
  /**
    @brief Merges two bags, where an option of the left bag replaces any option of the right bag
           that has the same identifier

    The result is `kwk::right_merge(right, left)`: the options of `right` whose identifiers are
    absent from `left`, then every option of `left`.

    @param left the bag whose options are all kept.
    @param right the bag whose options `left` replaces.
    @return the merged bag.

    ## Example:
    @snippet{trimleft} doc/developer/options_internals.cpp left_merge
  **/
  //================================================================================================================
  template<int AFlags, typename AValues, int BFlags, typename BValues>
  [[nodiscard]] constexpr auto left_merge(kwk::options<AFlags, AValues> const& left,
                                          kwk::options<BFlags, BValues> const& right)
  {
    return right_merge(right, left);
  }

  // Catch invalid option construction
  template<typename T>
    requires(!kumi::concepts::record_type<T>)
  struct options<-1, T>
  {
    static_assert(kumi::concepts::record_type<T>, "Duplicate setting in options definition");
    template<typename... Os> options(Os&&...) = delete;
  };

  template<kumi::concepts::field... Os>
    requires(!kumi::concepts::uniquely_named<Os...>)
  options(Os&&...) -> options<-1, kumi::tuple<Os...>>;
}
