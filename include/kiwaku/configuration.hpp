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
#include <cstddef>
#include <cstdlib>
#include <source_location>

#if !defined(KIWAKU_DEVICE_PASS)
#include <iostream>
#endif

#if __has_include(<kwk_config.hpp>)
#include <kwk_config.hpp>
#else
namespace kwk::config
{
  //====================================================================================================================
  //! @ingroup configuration
  //! @brief User settings that replace the library defaults
  //!
  //! Empty in the library. A `kwk_config.hpp` on the include path defines it instead, and each
  //! member it declares replaces one default of `kwk::config`.
  //!
  //! ## Example:
  //! @include config/doc/kwk_config.hpp
  //! @include config/doc/overrides.cpp
  //====================================================================================================================
  struct overrides
  {
  };
}
#endif

namespace kwk::__
{
  template<typename O> struct size_override
  {
    using type = std::ptrdiff_t;
  };

  template<typename O>
    requires requires { typename O::size_type; }
  struct size_override<O>
  {
    using type = typename O::size_type;
  };

  template<typename O> struct index_override
  {
    using type = std::ptrdiff_t;
  };

  template<typename O>
    requires requires { typename O::index_type; }
  struct index_override<O>
  {
    using type = typename O::index_type;
  };

  template<typename O> struct position_override
  {
    using type = std::size_t;
  };

  template<typename O>
    requires requires { typename O::position_type; }
  struct position_override<O>
  {
    using type = typename O::position_type;
  };

  template<typename O> constexpr std::size_t stack_limit_of() noexcept
  {
    if constexpr(requires { O::stack_limit(); }) return O::stack_limit();
    else return 4096;
  }
}

//======================================================================================================================
//! @namespace kwk::config
//! @brief Library configuration
//!
//! Numeric types of the library, and the user settings that replace them.
//======================================================================================================================
namespace kwk::config
{
  //====================================================================================================================
  //! @ingroup configuration
  //! @brief Type of the run-time extents and strides
  //!
  //! Returned by `size()` and `cosize()`. Defaults to `std::ptrdiff_t`. A `size_type` member of
  //! `kwk::config::overrides` replaces it.
  //!
  //! ## Example:
  //! @include doc/configuration.cpp
  //====================================================================================================================
  using size_type     = typename __::size_override<overrides>::type;

  //====================================================================================================================
  //! @ingroup configuration
  //! @brief Type of an index of an element in a collection
  //!
  //! Defaults to `std::ptrdiff_t`. An `index_type` member of `kwk::config::overrides` replaces it.
  //!
  //! ## Example:
  //! @include doc/configuration.cpp
  //====================================================================================================================
  using index_type    = typename __::index_override<overrides>::type;

  //====================================================================================================================
  //! @ingroup configuration
  //! @brief Type of the flat index of an element in a collection
  //!
  //! Defaults to `std::size_t`. A `position_type` member of `kwk::config::overrides` replaces it.
  //!
  //! ## Example:
  //! @include doc/configuration.cpp
  //====================================================================================================================
  using position_type = typename __::position_override<overrides>::type;

  //====================================================================================================================
  //! @ingroup configuration
  //! @brief Largest region, in bytes, that a table stores inline
  //!
  //! Returns 4096 by default. A static `constexpr` function `stack_limit()` of
  //! `kwk::config::overrides` replaces it.
  //!
  //! A table built without an allocator stores its elements inline when its shape and its strides
  //! are static and its region spans at most `stack_limit()` bytes, and on the heap otherwise.
  //!
  //! ## Example:
  //! @include doc/configuration.cpp
  //====================================================================================================================
  [[nodiscard]] constexpr std::size_t stack_limit() noexcept
  {
    return __::stack_limit_of<overrides>();
  }
}

namespace kwk::__
{
#if !defined(KIWAKU_DEVICE_PASS)
  template<typename Overrides, typename... Extra>
  KIWAKU_HIDDEN_ABI void
  report(char const* condition, std::source_location location, Extra const&... extra)
  {
    if constexpr(requires { Overrides::assertion_failed(condition, location, extra...); })
      Overrides::assertion_failed(condition, location, extra...);
    else
    {
      std::cerr << location.file_name() << ':' << location.line() << ": "
                << location.function_name() << ": assertion `" << condition << "` failed";
      ((std::cerr << ' ' << extra), ...);
      std::cerr << std::endl;
    }
  }
#endif

  template<typename... Extra>
  [[noreturn]] KIWAKU_HIDDEN_ABI void
  assertion_failed([[maybe_unused]] char const*          condition,
                   [[maybe_unused]] std::source_location location,
                   [[maybe_unused]] Extra const&... extra)
  {
#if defined(KIWAKU_DEVICE_PASS)
    __builtin_trap();
#else
    report<config::overrides>(condition, location, extra...);
    std::abort();
#endif
  }
}

//======================================================================================================================
//! @ingroup configuration
//! @brief Checks a run-time condition in every build
//!
//! If `COND` is false, writes a diagnostic on the standard error stream and calls `std::abort()`.
//! The diagnostic contains the text of `COND`, the file, the line, the function name, and the extra
//! arguments. `NDEBUG` has no effect on it.
//!
//! A static function `assertion_failed(char const*, std::source_location, auto const&...)` of
//! `kwk::config::overrides` replaces the diagnostic. It receives the text of `COND`, the location
//! of the call, and the extra arguments, and `std::abort()` is still called after it returns.
//!
//! A `KIWAKU_ASSERT` defined before the first KIWAKU header replaces this macro.
//!
//! @param COND Expression converted to `bool`.
//! @param ...  Values appended to the diagnostic.
//======================================================================================================================
#if !defined(KIWAKU_ASSERT)
#define KIWAKU_ASSERT(COND, ...)                                                                   \
  (static_cast<bool>(COND)                                                                         \
       ? void(0)                                                                                   \
       : ::kwk::__::assertion_failed(#COND,                                                        \
                                     std::source_location::current() __VA_OPT__(, ) __VA_ARGS__))
#endif

//======================================================================================================================
//! @ingroup configuration
//! @brief Checks a run-time condition unless `NDEBUG` is defined
//!
//! If `NDEBUG` is defined where `kiwaku/configuration.hpp` is included, does nothing and does not
//! evaluate `COND`. Otherwise expands to `KIWAKU_ASSERT(COND, ...)`. A `KIWAKU_ASSUME` defined
//! before the first KIWAKU header replaces this macro.
//!
//! @param COND Expression converted to `bool`.
//! @param ...  Values appended to the diagnostic.
//======================================================================================================================
#if !defined(KIWAKU_ASSUME)
#if defined(NDEBUG)
#define KIWAKU_ASSUME(COND, ...) static_cast<void>(sizeof(COND))
#else
#define KIWAKU_ASSUME(COND, ...) KIWAKU_ASSERT(COND __VA_OPT__(, ) __VA_ARGS__)
#endif
#endif
