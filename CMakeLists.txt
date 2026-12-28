#===- CMakeLists.txt ------------------------------------------------------===//
#*   ____ __  __       _        _     _     _        *
#*  / ___|  \/  | __ _| | _____| |   (_)___| |_ ___  *
#* | |   | |\/| |/ _` | |/ / _ \ |   | / __| __/ __| *
#* | |___| |  | | (_| |   <  __/ |___| \__ \ |_\__ \ *
#*  \____|_|  |_|\__,_|_|\_\___|_____|_|___/\__|___/ *
#*                                                   *
#===----------------------------------------------------------------------===//
# Copyright © 2026 Paul Bowen-Huggett
# 
# Permission is hereby granted, free of charge, to any person obtaining
# a copy of this software and associated documentation files (the
# “Software”), to deal in the Software without restriction, including
# without limitation the rights to use, copy, modify, merge, publish,
# distribute, sublicense, and/or sell copies of the Software, and to
# permit persons to whom the Software is furnished to do so, subject to
# the following conditions:
# 
# The above copyright notice and this permission notice shall be
# included in all copies or substantial portions of the Software.
# 
# THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND,
# EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
# MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
# NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE
# LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION
# OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
# WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
# 
# SPDX-License-Identifier: MIT
#===----------------------------------------------------------------------===//
cmake_minimum_required(VERSION 3.22)
project (peejay VERSION 2.5 LANGUAGES CXX)
cmake_policy(SET CMP0077 NEW)

include(CheckCXXCompilerFlag)
include(CheckLinkerFlag)
include(FetchContent)
include(GNUInstallDirs)

# The tests and examples are on by default only when peejay is the top-level
# project so that clients don't build them (or download their dependencies).
option(PEEJAY_UNITTEST "Enable unit tests" ${PROJECT_IS_TOP_LEVEL})
option(PEEJAY_SYSTEMTEST "Enable the peejay system tests" ${PROJECT_IS_TOP_LEVEL})
option(PEEJAY_DOC_EXAMPLES "Enable build of the documentation example code" ${PROJECT_IS_TOP_LEVEL})
option(PEEJAY_WERROR "Compiler warnings are errors")
option(PEEJAY_COVERAGE "Generate Source-based Coverage")
option(PEEJAY_FUZZTEST "Enable fuzztest (requires PEEJAY_UNITTEST to be enabled)" No)
option(PEEJAY_MPROTECT_VARIANT "Enable mprotect variant" No)
option(PEEJAY_MINIMAL_ERROR_MESSAGES "Error messages are just the error number" No)
option(PEEJAY_KLEE_DUMMY "Add dummy targets to test compile the KLEE sources" No)
option(PEEJAY_SANITIZE "Enable AddressSanitizer and UndefinedBehaviorSanitizer (GCC/Clang only)" No)

if(NOT PEEJAY_UNITTEST)
  set(ICUBABY_UNIT_TESTS No CACHE BOOL "Disable icubaby unit tests")
endif()

FetchContent_Declare(
  googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG HEAD
)
FetchContent_Declare(
  icubaby
  GIT_REPOSITORY https://github.com/paulhuggett/icubaby.git
  GIT_TAG v1.6
)
FetchContent_Declare(
  jsontestsuite
  GIT_REPOSITORY https://github.com/nst/JSONTestSuite.git
  GIT_TAG HEAD
)

# A custom target from which the installs will hang.
add_custom_target (
  install-peejay
  COMMAND "${CMAKE_COMMAND}" -D CMAKE_INSTALL_COMPONENT=peejay -P
          "${CMAKE_BINARY_DIR}/cmake_install.cmake"
  USES_TERMINAL
)

# flag if available
# ~~~~~~~~~~~~~~~~~
# If the compiler accepts the command-line flag given by the
# 'flag' parameter, 'result' is set to flag otherwise to an
# empty string.
function(peejay_flag_if_available flag result)
  string(MAKE_C_IDENTIFIER "PEEJAY_HAS_${flag}" flag_var)
  check_cxx_compiler_flag(${flag} ${flag_var})
  if (${flag_var})
    set(${result} ${flag} PARENT_SCOPE)
  else()
    unset(${result} PARENT_SCOPE)
  endif()
endfunction()

# setup peejay target
# ~~~~~~~~~~~~~~~~~~~
function (peejay_setup_target target)
  set(clang_options
    -Weverything
    -Wno-c++14-extensions
    -Wno-c++98-compat
    -Wno-c++98-compat-pedantic
    -Wno-exit-time-destructors
    -Wno-padded
    -Wno-weak-vtables
  )
  set(gcc_options -Wall -Wextra -pedantic -Wno-maybe-uninitialized)
  set(msvc_options
    -W4     # enable lots of warnings
    -wd4068 # unknown pragma
    -wd4324 # structure was padded due to alignment specifier
  )
  target_compile_features(${target} PUBLIC cxx_std_20)
  if (CMAKE_CXX_COMPILER_ID MATCHES "Clang$")
    # Set flags that are not available in all versions of clang.
    set(extra_flags
      -Wno-c++20-compat
      -Wno-c++2a-compat
      -Wno-covered-switch-default
      -Wno-ctad-maybe-unsupported
      -Wno-missing-include-dirs
      -Wno-poison-system-directories
      -Wno-unsafe-buffer-usage
      -Wno-switch-enum
      -Wno-weak-vtables
    )
    foreach(flag ${extra_flags})
      peejay_flag_if_available(${flag} new_flag)
      list(APPEND clang_options ${new_flag})
    endforeach()
  endif ()

  if (PEEJAY_WERROR)
    list(APPEND clang_options -Werror)
    list(APPEND gcc_options -Werror)
    list(APPEND msvc_options /WX)
  endif ()

  if(PEEJAY_COVERAGE)
    list(APPEND gcc_options -fprofile-arcs -ftest-coverage)
    list(APPEND clang_options -fprofile-instr-generate -fcoverage-mapping)
  endif(PEEJAY_COVERAGE)

  if(PEEJAY_SANITIZE)
    list(APPEND gcc_options -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
    list(APPEND clang_options -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
  endif(PEEJAY_SANITIZE)

  target_compile_definitions(${target}
    PUBLIC
    $<$<BOOL:${PEEJAY_FUZZTEST}>:PEEJAY_FUZZTEST=1>
    $<$<BOOL:${PEEJAY_MPROTECT_VARIANT}>:PEEJAY_MPROTECT_VARIANT=1>
    $<$<BOOL:${PEEJAY_MINIMAL_ERROR_MESSAGES}>:PEEJAY_MINIMAL_ERROR_MESSAGES=1>
  )

  target_compile_features(${target} PUBLIC cxx_std_20)
  # Produce PIC so that PJ static libraries can be used in a shared library.
  set_target_properties(${target} PROPERTIES POSITION_INDEPENDENT_CODE Yes)

  target_compile_options(${target}
    PRIVATE
    $<$<OR:$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>>:${clang_options}>
    $<$<CXX_COMPILER_ID:GNU>:${gcc_options}>
    $<$<CXX_COMPILER_ID:MSVC>:${msvc_options}>
  )
  target_link_options(${target}
    PRIVATE
    $<$<OR:$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>>:${clang_options}>
    $<$<CXX_COMPILER_ID:GNU>:${gcc_options}>
    $<$<CXX_COMPILER_ID:MSVC>:>
  )

  # If the link step supports -Wl,-Map generate a map file from the link.
  check_linker_flag (CXX "LINKER:-Map=map.txt" map_supported)
  if (map_supported)
    target_link_options (${target} PRIVATE "LINKER:-Map=$<TARGET_FILE_DIR:${target}>/map.txt")
  endif ()
endfunction (peejay_setup_target)

# disable exceptions
# ~~~~~~~~~~~~~~~~~~
# Compiles a target with exceptions disabled. Used to check that the library
# supports programs that are built in that way.
function (peejay_disable_exceptions target)
  target_compile_options(${target}
    PRIVATE
    # -EHs-c- turns off the -EHsc that CMake passes by default. Warning 4577 is
    # "'noexcept' used with no exception handling mode specified".
    $<$<CXX_COMPILER_ID:MSVC>:-EHs-c- -wd4577>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-fno-exceptions>
  )
  # Tells the Microsoft standard library that exceptions are disabled.
  target_compile_definitions(${target} PRIVATE $<$<CXX_COMPILER_ID:MSVC>:_HAS_EXCEPTIONS=0>)
endfunction (peejay_disable_exceptions)


set(include_dir "${CMAKE_CURRENT_SOURCE_DIR}/include")
set(peejay_matchers
  "${include_dir}/peejay/matchers/array.hpp"
  "${include_dir}/peejay/matchers/eof.hpp"
  "${include_dir}/peejay/matchers/number.hpp"
  "${include_dir}/peejay/matchers/object.hpp"
  "${include_dir}/peejay/matchers/root.hpp"
  "${include_dir}/peejay/matchers/string.hpp"
  "${include_dir}/peejay/matchers/token.hpp"
  "${include_dir}/peejay/matchers/whitespace.hpp"
)
set(peejay_details
  "${include_dir}/peejay/details/arrayvec.hpp"
  "${include_dir}/peejay/details/big_uint.hpp"
  "${include_dir}/peejay/details/number_accumulator.hpp"
  "${include_dir}/peejay/details/parser_impl.hpp"
  "${include_dir}/peejay/details/pointer_based_iterator.hpp"
  "${include_dir}/peejay/details/portab.hpp"
  "${include_dir}/peejay/details/states.hpp"
  "${include_dir}/peejay/details/string_accumulator.hpp"
  "${include_dir}/peejay/details/uinteger.hpp"
  "${include_dir}/peejay/details/type_list.hpp"
  "${include_dir}/peejay/details/variant.hpp"
)
set(peejay_rules
  "${include_dir}/peejay/rules/errors.hpp"
  "${include_dir}/peejay/rules/non_terminal_rule.hpp"
  "${include_dir}/peejay/rules/rule.hpp"
  "${include_dir}/peejay/rules/skip_rule.hpp"
  "${include_dir}/peejay/rules/terminals.hpp"
)
set(peejay_public
  "${include_dir}/peejay/concepts.hpp"
  "${include_dir}/peejay/error.hpp"
  "${include_dir}/peejay/json.hpp"
  "${include_dir}/peejay/null.hpp"
  "${include_dir}/peejay/dom.hpp"
  "${include_dir}/peejay/parser.hpp"
  "${include_dir}/peejay/writer.hpp"
)

# peejay is header-only so it is an INTERFACE library: nothing is compiled for it. The headers are listed as
# sources so that IDEs show them. The compiler warnings in peejay_setup_target() are applied to the headers by
# each of the targets that include them.
add_library(peejay INTERFACE
  ${peejay_public}
  ${peejay_rules}
  ${peejay_matchers}
  ${peejay_details}
)
# The same name that find_package(peejay) provides, for clients that use add_subdirectory() or FetchContent.
add_library(peejay::peejay ALIAS peejay)
source_group(public FILES ${peejay_public})
source_group(rules FILES ${peejay_rules})
source_group(matchers FILES ${peejay_matchers})
source_group(details FILES ${peejay_details})
target_include_directories(peejay INTERFACE
  $<BUILD_INTERFACE:${include_dir}>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_compile_features(peejay INTERFACE cxx_std_20)
target_compile_definitions(peejay
  INTERFACE
  $<$<BOOL:${PEEJAY_FUZZTEST}>:PEEJAY_FUZZTEST=1>
  $<$<BOOL:${PEEJAY_MPROTECT_VARIANT}>:PEEJAY_MPROTECT_VARIANT=1>
  $<$<BOOL:${PEEJAY_MINIMAL_ERROR_MESSAGES}>:PEEJAY_MINIMAL_ERROR_MESSAGES=1>
)
if(PEEJAY_FUZZTEST)
  # If we're fuzz testing, stop icubaby from dragging in Google Test.
  # This interferes with fuzztest's attempt to set up the library.
  set(ICUBABY_UNIT_TESTS No CACHE BOOL "Disable icubaby unit tests")
endif()
FetchContent_MakeAvailable(icubaby)
target_link_libraries(peejay INTERFACE icubaby)

if(PEEJAY_UNITTEST)
  enable_testing()
  set(google_test_targets gtest gmock gmock_main gtest_main)
  if(PEEJAY_FUZZTEST)
    set(FUZZTEST_FUZZING_MODE On)
    set(FUZZTEST_REPO_BRANCH "1635d42" CACHE STRING "FuzzTest repository branch.")
    message("Building fuzztest at tag " ${FUZZTEST_REPO_BRANCH})
    FetchContent_Declare(
      fuzztest
      GIT_REPOSITORY https://github.com/google/fuzztest.git
      GIT_TAG ${FUZZTEST_REPO_BRANCH}
    )

    FetchContent_MakeAvailable(fuzztest)
    fuzztest_setup_fuzzing_flags()

    foreach(target ${google_test_targets})
      target_compile_features(${target} PUBLIC cxx_std_20)
    endforeach()
  else()
    # Tell gtest to link against the "Multi-threaded Debug DLL runtime library" on
    # Windows.
    set(gtest_force_shared_crt On CACHE BOOL "Always use msvcrt.dll")
    # We don't want to install either gtest or gmock.
    set(INSTALL_GTEST Off CACHE BOOL "Disable gtest install")
    set(INSTALL_GMOCK Off CACHE BOOL "Disable gmock install")
    FetchContent_MakeAvailable(googletest)
    include(GoogleTest)

    # Adjust some compilation options for the googletest targets
    foreach(target ${google_test_targets})
      target_compile_features(${target} PUBLIC cxx_std_20)
      foreach(flag "-Wno-implicit-int-float-conversion")
        peejay_flag_if_available(${flag} new_flag)
        list(APPEND gclang_options ${new_flag})
      endforeach()
      target_compile_definitions(${target} PUBLIC GTEST_REMOVE_LEGACY_TEST_CASEAPI_=1)
      target_compile_options(${target} PRIVATE $<$<OR:$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>>:${gclang_options}>)
      target_link_options   (${target} PRIVATE $<$<OR:$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>>:${gclang_options}>)
    endforeach()
  endif(PEEJAY_FUZZTEST)
endif(PEEJAY_UNITTEST)

add_subdirectory(unit_tests)
add_subdirectory(klee)
if(PEEJAY_DOC_EXAMPLES)
  add_subdirectory(docs/examples)
endif(PEEJAY_DOC_EXAMPLES)

install(
  TARGETS peejay
  EXPORT peejay
)
install(
  DIRECTORY "${include_dir}/peejay"
  DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
  COMPONENT peejay
  FILES_MATCHING PATTERN "*.hpp"
)

# Install a CMake package so that clients can use find_package(peejay) and link
# with the peejay::peejay target.
set(peejay_config_dir "${CMAKE_INSTALL_LIBDIR}/cmake/peejay")
install(
  EXPORT peejay
  NAMESPACE peejay::
  FILE peejayTargets.cmake
  DESTINATION "${peejay_config_dir}"
  COMPONENT peejay
)
include(CMakePackageConfigHelpers)
configure_package_config_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/cmake/peejayConfig.cmake.in"
  "${CMAKE_CURRENT_BINARY_DIR}/peejayConfig.cmake"
  INSTALL_DESTINATION "${peejay_config_dir}"
)
write_basic_package_version_file(
  "${CMAKE_CURRENT_BINARY_DIR}/peejayConfigVersion.cmake"
  COMPATIBILITY SameMajorVersion
)
install(
  FILES
    "${CMAKE_CURRENT_BINARY_DIR}/peejayConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/peejayConfigVersion.cmake"
  DESTINATION "${peejay_config_dir}"
  COMPONENT peejay
)


#
# dump
#
add_executable(pj2-dump main.cpp)
peejay_setup_target(pj2-dump)
target_link_libraries(pj2-dump PRIVATE peejay)
add_test(NAME pj2-dump COMMAND sh -c "echo [1] | $<TARGET_FILE:pj2-dump>")
add_test(NAME "pj2-dump (missing file)" COMMAND sh -c "! $<TARGET_FILE:pj2-dump> DOES_NOT_EXIST")

if (TARGET gtest AND PEEJAY_UNITTEST)
  set (prelink_target pj2-dump)
  set (test_target pj2-unittests)
  set (out_xml "${CMAKE_BINARY_DIR}/${test_target}.xml")
  add_custom_command (
    TARGET ${prelink_target}
    PRE_LINK
    COMMAND "$<TARGET_FILE:${test_target}>" "--gtest_output=xml:${out_xml}"
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    COMMENT "Running PJ unit tests"
    BYPRODUCTS ${out_xml}
    VERBATIM
  )
  add_dependencies(pj2-dump ${test_target})
endif ()

if(PEEJAY_SYSTEMTEST)
  FetchContent_MakeAvailable(jsontestsuite)
  find_package(Python3 COMPONENTS Interpreter)
  if(Python3_FOUND)
    add_custom_target(pj2-check
      "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/run_jsontestsuite.py"
        "$<TARGET_FILE:pj2-dump>" "${jsontestsuite_SOURCE_DIR}/test_parsing"
      DEPENDS pj2-dump
      VERBATIM
    )
  endif()
endif()
