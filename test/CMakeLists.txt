##======================================================================================================================
##  KIWAKU - Shape Up Your Data
##  Copyright : KIWAKU Project Contributors
##  SPDX-License-Identifier: BSL-1.0
##======================================================================================================================
copa_setup_test_targets()
set(ROOT "${CMAKE_SOURCE_DIR}/test")

## The precompiled header (the kiwaku umbrella, `copa_setup_pch` in the root) is shared by
## every test TU via `REUSE_FROM`. The `PCH <target>` arg is only passed when a PCH was set up
## : an empty `PCH` keyword would swallow the next argument in `cmake_parse_arguments`.
if(PROJECT_PCH_TARGET)
  set(KIWAKU_TEST_PCH PCH ${PROJECT_PCH_TARGET})
endif()

copa_glob_unit(
  QUIET
  PATTERN "unit/*.cpp"
  INTERFACE kiwaku_test ${KIWAKU_TEST_PCH}
  RELATIVE ${CMAKE_CURRENT_SOURCE_DIR})

## Compiled documentation examples : each doc/<name>.cpp is a standalone program that
## exercises the public API and is referenced from the headers via `@include doc/<name>.cpp`.
## Compiling and running them keeps the examples truthful ("does it correctly").
copa_glob_unit(
  QUIET
  PATTERN "doc/*.cpp"
  INTERFACE kiwaku_test ${KIWAKU_TEST_PCH}
  RELATIVE ${CMAKE_CURRENT_SOURCE_DIR})
