##======================================================================================================================
##  KIWAKU - Shape Up Your Data
##  Copyright : KIWAKU Project Contributors
##  SPDX-License-Identifier: BSL-1.0
##======================================================================================================================
option(KIWAKU_EXTERNAL_DEPENDENCIES "Take dependencies from the environment instead of fetching them" OFF)

##======================================================================================================================
## Retrieve a package declared below, from the environment or by CPM
##======================================================================================================================
macro(kiwaku_get_package name)
  if(KIWAKU_EXTERNAL_DEPENDENCIES)
    find_package(${name} CONFIG REQUIRED)
  else()
    CPMGetPackage(${name})
  endif()
endmacro()

if(KIWAKU_EXTERNAL_DEPENDENCIES)
  if(NOT COPACABANA_SOURCE_DIR)
    message(FATAL_ERROR "[${PROJECT_NAME}] - dependencies from the environment need COPACABANA_SOURCE_DIR")
  endif()
  return()
endif()

include(${CMAKE_CURRENT_LIST_DIR}/CPM.cmake)

##======================================================================================================================
## Retrieve dependencies
##======================================================================================================================
CPMAddPackage(
  NAME COPACABANA
  GITHUB_REPOSITORY jfalcou/copacabana
  VERSION 9
  GIT_TAG 3e627ca0ccb800cf0012f8772e21056bbbe160a0)

CPMDeclarePackage(
  TTS
  NAME TTS
  GITHUB_REPOSITORY jfalcou/tts
  GIT_TAG 4.0
  SYSTEM YES
  OPTIONS "TTS_BUILD_TEST OFF" "TTS_BUILD_DOCUMENTATION OFF" "TTS_QUIET ON")

CPMDeclarePackage(
  SPY
  NAME SPY
  GITHUB_REPOSITORY jfalcou/spy
  GIT_TAG v3.0.0
  SYSTEM YES
  OPTIONS "SPY_BUILD_TEST OFF" "SPY_BUILD_DOCUMENTATION OFF" "SPY_QUIET ON")

CPMDeclarePackage(
  KUMI
  NAME KUMI
  GITHUB_REPOSITORY jfalcou/kumi
  GIT_TAG a4daa51eabd21e2de648eea9524358ecd6fcc9e5
  SYSTEM YES
  OPTIONS "KUMI_BUILD_TEST OFF" "KUMI_BUILD_DOCUMENTATION OFF" "KUMI_QUIET ON")
