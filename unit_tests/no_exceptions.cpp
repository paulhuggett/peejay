//===- unit_tests/no_exceptions.cpp ---------------------------------------===//
// Copyright © 2026 Paul Bowen-Huggett
//
// Permission is hereby granted, free of charge, to any person obtaining
// a copy of this software and associated documentation files (the
// “Software”), to deal in the Software without restriction, including
// without limitation the rights to use, copy, modify, merge, publish,
// distribute, sublicense, and/or sell copies of the Software, and to
// permit persons to whom the Software is furnished to do so, subject to
// the following conditions:
//
// The above copyright notice and this permission notice shall be
// included in all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND,
// EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
// MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
// NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE
// LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION
// OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
// WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
//
// SPDX-License-Identifier: MIT
//===----------------------------------------------------------------------===//
/// \file no_exceptions.cpp
/// \brief Checks that the library works in a program that is compiled with exceptions disabled.

#include <csignal>
#include <cstdlib>
#include <iostream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "peejay/dom.hpp"
#include "peejay/json.hpp"
#include "peejay/null.hpp"
#include "peejay/rules/non_terminal_rule.hpp"
#include "peejay/writer.hpp"

#ifdef __cpp_exceptions
#error "This file must be compiled with exceptions disabled"
#endif

// Compile every member function of arrayvec<>. Constructing a std::string can throw, so this includes the functions
// that remove new elements if an exception is thrown.
template class peejay::arrayvec<std::string, 4>;

namespace {

using namespace std::string_view_literals;

constexpr auto input = u8R"(["a","b"])"sv;

bool check_null() {
  auto p = peejay::make_parser(peejay::null{});
  p.input(input).eof();
  return !p.has_error();
}

bool check_writer() {
  std::string out;
  auto p = peejay::make_parser(peejay::make_writer(std::back_inserter(out)));
  p.input(input).eof();
  return !p.has_error() && out == R"(["a","b"])";
}

bool check_dom() {
  using element = peejay::dom::dom<>::element;
  peejay::parser<peejay::dom::dom<>> p;
  std::optional<element> const root = p.input(input).eof();
  return root && root->get_if<element::array>()->size() == 2U;
}

bool check_rules() {
  using policies = peejay::default_policies;
  using strings = std::vector<std::string>;
  strings out;
  peejay::rules::context<policies, peejay::rules::homogeneous_array_rule<policies, strings>> ctx{&out};
  auto p = ctx.make_parser();
  p.input(input).eof();
  return !p.has_error() && out == strings{"a", "b"};
}

/// A string that has no default constructor.
struct immutable_string {
  explicit immutable_string(std::string&& s) : value{std::move(s)} {}
  std::string const value;
};

using immutable_strings = std::vector<immutable_string>;
using immutable_strings_rule =
    peejay::rules::homogeneous_array_rule<peejay::default_policies, immutable_strings,
                                          peejay::rules::string_rule<peejay::default_policies, std::string>, 0,
                                          std::string>;

bool check_draft_rules() {
  immutable_strings out;
  peejay::rules::context<peejay::default_policies, immutable_strings_rule> ctx{&out};
  auto p = ctx.make_parser();
  p.input(input).eof();
  return !p.has_error() && out.size() == 2U && out[0].value == "a" && out[1].value == "b";
}

/// Checks that a complete draft is appended if the parse then fails.
bool check_draft_rules_after_error() {
  immutable_strings out;
  peejay::rules::context<peejay::default_policies, immutable_strings_rule> ctx{&out};
  auto p = ctx.make_parser();
  p.input(u8R"(["a"!)"sv).eof();
  return p.has_error() && out.size() == 1U && out[0].value == "a";
}

bool check_arrayvec() {
  std::vector<std::string> const src{"a", "b"};
  peejay::arrayvec<std::string, 4> from_range(src.begin(), src.end());
  peejay::arrayvec<std::string, 4> const from_count(2U, "c");
  from_range.resize(3U);
  return from_range == peejay::arrayvec<std::string, 4>{"a", "b", ""} &&
         from_count == peejay::arrayvec<std::string, 4>{"c", "c"} && from_range.at(1U) == "b";
}

/// Checks that arrayvec<>::at() calls std::abort() if the index is out of range. The program exits with success if it
/// does, so this must be the last of the checks. A handler for a signal raised by abort() may call std::exit(), which,
/// unlike std::_Exit(), lets the coverage data be written.
void check_at_aborts() {
#ifdef _MSC_VER
  // Don't show a dialog box.
  _set_abort_behavior(0U, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif
  (void)std::signal(SIGABRT, [](int) { std::exit(EXIT_SUCCESS); });
  peejay::arrayvec<int, 2> v{1};
  (void)v.at(1U);
}

}  // end anonymous namespace

int main() {
  if (!check_null() || !check_writer() || !check_dom() || !check_rules() || !check_draft_rules() ||
      !check_draft_rules_after_error() || !check_arrayvec()) {
    std::cerr << "A check failed\n";
    return EXIT_FAILURE;
  }
  check_at_aborts();
  std::cerr << "arrayvec<>::at() did not abort\n";
  return EXIT_FAILURE;
}
