//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

//======================================================================================================================
/**
  @namespace kwk
  @brief Root namespace for KIWAKU
**/
//======================================================================================================================
namespace kwk
{
  //====================================================================================================================
  /**
    @defgroup configuration Configuration
    @brief    Library build metadata and configuration knobs

    The version this header was built from and the three `kwk::config` numeric-domain knobs ; a user
  overrides the defaults via `kwk_config.hpp` on their include path.
  **/
  //====================================================================================================================

  //====================================================================================================================
  /**
    @ingroup configuration
    @brief The version this header was built from, as major.minor.patch

    ## Example:
    @include doc/configuration.cpp
  **/
  //====================================================================================================================
  inline constexpr char const* version = "0.1.0";
}

#include <kiwaku/configuration.hpp>
#include <kiwaku/traits.hpp>
#include <kiwaku/concepts.hpp>
#include <kiwaku/utility.hpp>
#include <kiwaku/memory.hpp>
#include <kiwaku/settings.hpp>
#include <kiwaku/container.hpp>
