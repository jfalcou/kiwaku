##======================================================================================================================
##  KIWAKU - Shape Up Your Data
##  Copyright : KIWAKU Project Contributors
##  SPDX-License-Identifier: BSL-1.0
##======================================================================================================================
copa_setup_test_targets()
target_include_directories(kiwaku_test INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/unit/include)

if(KIWAKU_USE_PCH)
  set(KIWAKU_DOC_PCH PCH kiwaku_docs_pch)
  set(KIWAKU_TEST_PCH PCH kiwaku_test_pch)
endif()

copa_glob_unit(
  QUIET
  PATTERN "unit/*.cpp"
  INTERFACE kiwaku_test ${KIWAKU_TEST_PCH}
  RELATIVE ${CMAKE_CURRENT_SOURCE_DIR})

copa_glob_unit(
  QUIET
  PATTERN "doc/*.cpp"
  INTERFACE kiwaku_docs ${KIWAKU_DOC_PCH}
  RELATIVE ${CMAKE_CURRENT_SOURCE_DIR})

copa_glob_failure_unit(
  QUIET
  PATTERN "failure/*.cpp"
  INTERFACE kiwaku_test
  RELATIVE ${CMAKE_CURRENT_SOURCE_DIR})

add_library(kiwaku_test_config INTERFACE)
target_link_libraries(kiwaku_test_config INTERFACE kiwaku_test)
target_include_directories(kiwaku_test_config INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/config/unit)

copa_glob_unit(
  QUIET
  PATTERN "config/unit/*.cpp"
  INTERFACE kiwaku_test_config
  RELATIVE ${CMAKE_CURRENT_SOURCE_DIR})

add_library(kiwaku_docs_config INTERFACE)
target_link_libraries(kiwaku_docs_config INTERFACE kiwaku_docs)
target_include_directories(kiwaku_docs_config INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/config/doc)

copa_glob_unit(
  QUIET
  PATTERN "config/doc/*.cpp"
  INTERFACE kiwaku_docs_config
  RELATIVE ${CMAKE_CURRENT_SOURCE_DIR})
