#===- docs/examples/CMakeLists.txt ----------------------------------------===//
# Copyright © 2026 Paul Bowen-Huggett
# SPDX-License-Identifier: MIT
#===----------------------------------------------------------------------===//
# Builds the example programs that are included in the documentation and runs
# each of them as a test so that the documentation stays correct.

set(peejay_doc_examples
  home
  home_dom
  howto_bytes
  howto_char_input
  howto_errors
  howto_policies
  howto_reference
  howto_stop_early
  howto_utf8
  howto_rules_array
  howto_rules_custom
  howto_rules_draft
  howto_rules_enum
  howto_rules_fixed
  howto_rules_lenient
  howto_rules_optional
  howto_walk_dom
  index1
  index2
  index3
  tutorial_1_validate
  tutorial_2_dom
  tutorial_3_backend
  tutorial_5_rules
)
foreach(example ${peejay_doc_examples})
  add_executable(${example} ${example}.cpp)
  setup_peejay_target(${example})
  target_link_libraries(${example} PRIVATE peejay::peejay)
  add_test(NAME "doc example ${example}" COMMAND ${example})
endforeach()

# This example reads its input from stdin.
add_executable(tutorial_4_stream tutorial_4_stream.cpp)
setup_peejay_target(tutorial_4_stream)
target_link_libraries(tutorial_4_stream PRIVATE peejay::peejay)
add_test(NAME "doc example tutorial_4_stream" COMMAND sh -c "echo '[1, 2]' | $<TARGET_FILE:tutorial_4_stream>")

# Compile (but don't link or run) all of the examples with exceptions disabled
# to check that the library supports it.
set(no_exceptions_sources tutorial_4_stream.cpp)
foreach(example ${peejay_doc_examples})
  list(APPEND no_exceptions_sources ${example}.cpp)
endforeach()
add_library(peejay-doc-examples-no-exceptions OBJECT ${no_exceptions_sources})
setup_peejay_target(peejay-doc-examples-no-exceptions)
disable_exceptions(peejay-doc-examples-no-exceptions)
target_link_libraries(peejay-doc-examples-no-exceptions PRIVATE peejay::peejay)
