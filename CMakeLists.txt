##======================================================================================================================
##  KIWAKU - Shape Up Your Data
##  Copyright : KIWAKU Project Contributors
##  SPDX-License-Identifier: BSL-1.0
##======================================================================================================================
cmake_minimum_required(VERSION 3.28)
project(kiwaku LANGUAGES CXX)

##======================================================================================================================
include(${PROJECT_SOURCE_DIR}/cmake/dependencies.cmake)
kiwaku_get_package(KUMI)
kiwaku_get_package(SPY)

##======================================================================================================================
## Project setup via copacabana
##======================================================================================================================
set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} ${PROJECT_SOURCE_DIR}/cmake ${COPACABANA_SOURCE_DIR}/copacabana/cmake)
include(${COPACABANA_SOURCE_DIR}/copacabana/cmake/copacabana.cmake)
copa_project_version(
  MAJOR 0
  MINOR 1
  PATCH 0
  REPOSITORY https://github.com/jfalcou/kiwaku)

##======================================================================================================================
## Options, each remembered for the summary below
##======================================================================================================================
copa_add_option(KIWAKU_BUILD_TEST "Build tests for KIWAKU" ${PROJECT_IS_TOP_LEVEL} LABEL "Unit tests")
copa_add_option(KIWAKU_USE_PCH "Build unit tests with a precompiled header" ON LABEL "Precompiled header")
copa_add_option(KIWAKU_BUILD_DOCUMENTATION "Build Doxygen for KIWAKU" OFF LABEL "Doxygen")
copa_add_option(KIWAKU_ENABLE_SANITIZERS "Build tests with AddressSanitizer + UndefinedBehaviorSanitizer" OFF
                LABEL "Sanitizers")
copa_add_option(KIWAKU_ENABLE_COVERAGE "Build tests with code coverage instrumentation" OFF LABEL "Coverage")
copa_add_option(KIWAKU_COMPILE_COST "Measure what every test unit costs to compile" OFF LABEL "Compile cost")
copa_add_option(KIWAKU_EXTERNAL_DEPENDENCIES "Take dependencies from the environment instead of fetching them" OFF
                LABEL "External dependencies")

##======================================================================================================================
## Summary Display
##======================================================================================================================
copa_show_options()

if(NOT KIWAKU_QUIET)
  set(QUIET_OPTION "")
else()
  set(QUIET_OPTION "QUIET")
endif()

##======================================================================================================================
## Pre-commit hooks setup targets
##======================================================================================================================
copa_setup_precommit_hooks(${QUIET_OPTION})

##======================================================================================================================
## Install Process setup
##======================================================================================================================
copa_setup_install(
  LIBRARY kiwaku
  FEATURES cxx_std_23
  DOC ${PROJECT_SOURCE_DIR}/LICENSE.md
  INCLUDE ${PROJECT_SOURCE_DIR}/include/kiwaku)

target_link_libraries(kiwaku_lib INTERFACE kumi::kumi spy::spy)

##======================================================================================================================
## Setup doxygen
##======================================================================================================================
if(KIWAKU_BUILD_DOCUMENTATION)
  copa_setup_doxygen(
    ${QUIET_OPTION}
    TARGET kiwaku-doxygen
    DESTINATION "${PROJECT_BINARY_DIR}/doc"
    GODBOLT_LIBRARIES kiwaku tts kumi spy
    COLOR_HUE 293
    COLOR_SATURATION 40)
endif()

##======================================================================================================================
## Tests setup
##======================================================================================================================
if(KIWAKU_BUILD_TEST)
  kiwaku_get_package(TTS)
  include(${PROJECT_SOURCE_DIR}/cmake/compiler.cmake)

  if(KIWAKU_ENABLE_SANITIZERS)
    copa_setup_sanitizers(kiwaku_opts ENABLE_ASAN ENABLE_UBSAN)
  endif()

  if(KIWAKU_USE_PCH)
    set(CMAKE_PCH_PROLOGUE "")
    copa_setup_pch(TARGET kiwaku_test INTERFACES kiwaku_test HEADERS include/kiwaku/kiwaku.hpp)
    copa_setup_pch(TARGET kiwaku_docs INTERFACES kiwaku_docs HEADERS include/kiwaku/kiwaku.hpp)
  endif()

  enable_testing()
  add_custom_target(kiwaku-unit COMMENT "Build KIWAKU unit test")
  add_subdirectory(test)

  if(KIWAKU_ENABLE_COVERAGE)
    copa_setup_coverage(kiwaku_opts)
  endif()

  if(KIWAKU_COMPILE_COST)
    copa_setup_compile_cost(kiwaku_test)
  endif()
endif()
