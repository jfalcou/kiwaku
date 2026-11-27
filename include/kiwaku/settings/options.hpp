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
    @brief A set of options represented as a kumi::record containing a combination of flags and
           values.

    The options class is a convenient way to represent a set of settings and flags. It is designed
    to store the values of the options and store the activated flags as a bitfield.

    The options class provides a way to check if a flag is activated and to access the values of the
    options.

    @tparam Flags a compile-time integer representing the activated flags as a bitfield.
    @tparam Values a kumi::record containing the values of the options.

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
      return std::forward_like<Self>(static_cast<base_t&>(self));
    }

    template<typename T> static constexpr bool validate()
    {
      return (Flags & (1 << T::enumerated_value)) != 0;
    }

  public:
    //================================================================================================================
    /**
      @brief Constructs an options object from a list of fields.

      The constructor takes a variadic list of fields, which can be either flags or values. The
      flags are used to compute the bitfield for the options, while the values are stored in the
      kumi::record.

      @tparam Os the field types.
      @param os the fields, each a flag or a value.
    **/
    //================================================================================================================
    template<kumi::concepts::field... Os>
    constexpr options(Os&&... os)
        : Values(__::as_values(KWK_FWD(os)...))
    {
    }

    //================================================================================================================
    /**
      @brief Inserts the activated flags and the values of the options in an output stream.

      The operator<< function is used to print the activated flags and the values of the options. It
      iterates over all the available flags and checks if they are activated, if so it prints their
      name. Then it prints the values of the options.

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

      The contains function checks if a flag is activated or if a value is present in the options.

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

      Returns if either:
        + A given flag is activated in the options, in which case it returns `true`.
        + A given identifier is present in the options, in which case it returns its associated
      value.
        + Otherwise, it returns `kumi::none`.

      @tparam Self the options' own type.
      @tparam T the identifier to look up.
      @param self the options object on which the lookup is performed.
      @param kw the identifier to look up.
      @return the value associated with the identifier if it is present in the options, `true` if it
              is an activated flag, or `kumi::none` otherwise.
    **/
    //================================================================================================================
    template<typename Self, kumi::concepts::identifier T>
    constexpr decltype(auto) operator[](this Self&& self, T const& kw) noexcept
    {
      if constexpr(std::remove_cvref_t<Self>::contains(T {}))
      {
        if constexpr(__::is_enumerated_v<T>)
          return kwk::__::maybe {std::forward_like<Self>(validate<T>())};
        else return kwk::__::maybe {std::forward_like<Self>(self.as_values())[ kw ]};
      }
      else return kwk::__::maybe<void> {};
    }
  };

  // Deduction guide for options, allows to construct an options object from a list of fields.
  template<kumi::concepts::field... Os>
    requires(kumi::concepts::uniquely_named<Os...>)
  options(Os&&...)
      -> options<(__::as_flags<Os> | ... | 0), decltype(__::as_values(std::declval<Os>()...))>;

  //================================================================================================================
  /**
    @brief Returns the content of a flag or value in the options or a default value.

    Returns if either:
    + A given flag is activated in the options, in which case it returns `true`.
    + A given identifier is present in the options, in which case it returns its associated value.
    + Otherwise, it returns `kumi::none`.

    @tparam T the identifier to look up.
    @param opts the option pack to retrieve data from.
    @return the value associated with the identifier if it is present in the options, `true` if it
            is an activated flag, or `kumi::none` otherwise.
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
    return KWK_FWD(opts)[ T ];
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
    // The (flags, values) a bag holds, read off its `kwk::options<Flags, Values>` type :
    // `strip_fields` rebuilds the bag with the same flags and the shrunken record.
    template<typename O> struct options_parts_of
    {
    };
    template<int F, kumi::concepts::product_type V> struct options_parts_of<kwk::options<F, V>>
    {
      using values               = V;
      static constexpr int flags = F;
    };

    // The loser's values the winner does not carry, in the loser's order. Walks the loser record
    // head-first, keeping the values whose identifier the winner does not hold. The record's
    // element types are the option values themselves (each names its identifier through
    // `identifier_type`), so the deduplication is a pure identifier comparison.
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

    // The bag with the fields whose identifier is among `Ids` removed, in one walk. The removal
    // set is a `kumi::tuple` of the identifier types themselves : `keep_lost`'s winner, so
    // `kumi::result::contains_t` matches an element exactly when its identifier names one of
    // `Ids` (a bare identifier type is its own tag in the family lookup). Rebuilt with the
    // original Flags (a flag is a bit, never a value) ; the stripped fields are value fields, so
    // the record shrinks and the Flags are untouched.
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
    @brief Merges two option bags, the right one winning on conflict.

    A setting present in both bags keeps the right bag's value; a setting present in only one bag
    is carried over. The merged bag's field order is deterministic : the left bag's surviving
    fields in their original order, then the right bag's fields in their original order. The flag
    bitfields are OR'ed — a flag can only be set, never explicitly cleared, so the bags cannot
    disagree on one.

    @param left the base bag, whose settings are overridden by `right`.
    @param right the overriding bag.
    @return a new bag holding the merged settings.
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
    @brief Merges two option bags, the left one winning on conflict.

    The mirror of `kwk::right_merge` : a setting present in both bags keeps the left bag's value.

    @param left the overriding bag.
    @param right the base bag, whose settings are overridden by `left`.
    @return a new bag holding the merged settings.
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
