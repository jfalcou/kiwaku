//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/detail/type_traits.hpp>
#include <kiwaku/concepts/range.hpp>
#include <kiwaku/settings/kind.hpp>
#include <kiwaku/settings/options.hpp>
#include <kiwaku/settings/source/source_option.hpp>
#include <kiwaku/utility/layout/shape.hpp>
#include <kiwaku/utility/range.hpp>

#include <ranges>

namespace kwk::__
{
  template<kwk::concepts::contiguous_range R>
  struct range_option : source_option<container_member_t<R>>
  {
    using type        = R;
    using source_type = std::remove_cvref_t<R>;
    using base        = source_option<container_member_t<R>>;
    using value_type  = std::remove_cvref_t<container_member_t<R>>;

    constexpr range_option()
        : base {nullptr}
        , size_(0)
    {
    }

    constexpr range_option(source_type& r)
        : base {kwk::data(r)}
        , size_(kwk::size(r))
    {
    }

    constexpr range_option(source_type const& r)
        : base {kwk::data(r)}
        , size_(kwk::size(r))
    {
    }

    constexpr range_option(source_type&& r)
        : base {kwk::data(r)}
        , size_(kwk::size(r))
    {
    }

    template<typename Self>
    constexpr auto&& operator()(this Self&& self, base::identifier_type const&)
    {
      using range_t = __::copy_cvref_t<Self, range_option>;
      return kwk::__::forward_like<Self>(static_cast<range_t&>(self));
    }

    template<typename CharT, typename Traits>
    friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                         range_option const&) noexcept
    {
      return os << "Source: " << kumi::typer<source_type>();
    }

    constexpr auto size() const { return size_; }

    std::size_t    size_;
  };

  // Range option deduction guide
  template<kwk::concepts::contiguous_range R> range_option(R&& r) -> range_option<R>;

  template<kwk::concepts::contiguous_range R>
  inline constexpr bool expiring_source_v<range_option<R>> = !std::ranges::borrowed_range<R>;

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Returns the pointer to the first element of a range source

    `range_option` is the source option of a contiguous range whose size is a run-time value, such
    as a `std::vector` or a `std::span<T>`. The builder calls `source_pointer` without a qualifier
    on the source option of a bag, and argument-dependent lookup selects this overload. The
    storage of a view starts at the pointer, and a table copies its elements from it.

    @param source the source option.
    @return the pointer to the first element.

    ## Example:
    @snippet{trimleft} doc/developer/options_internals.cpp source_pointer_range
  **/
  //====================================================================================================================
  template<typename T> constexpr auto source_pointer(range_option<T> const& source)
  {
    return source.data();
  }
}

namespace kwk::config
{
  template<kwk::concepts::contiguous_range R> struct preprocess_source<R>
  {
    // The base bag : the held range, its element kind, and its runtime extent (the owning-region
    // sizing reads it).
    static constexpr auto from(R&& r) noexcept
    {
      auto opt    = __::range_option {KIWAKU_FWD(r)};
      using opt_t = std::remove_cvref_t<decltype(opt)>;
      return kwk::options {KIWAKU_FWD(opt),
                           kwk::kind     = kwk::as<typename opt_t::element_type>(),
                           kwk::of_shape = kwk::__::shape_t {opt.size()}};
    }
  };
}
