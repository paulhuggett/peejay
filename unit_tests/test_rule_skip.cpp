//===- unit_tests/test_rule_skip.cpp --------------------------------------===//
//*             _            _    _        *
//*  _ __ _   _| | ___   ___| | _(_)_ __   *
//* | '__| | | | |/ _ \ / __| |/ / | '_ \  *
//* | |  | |_| | |  __/ \__ \   <| | |_) | *
//* |_|   \__,_|_|\___| |___/_|\_\_| .__/  *
//*                                |_|     *
//*                                        *
//===----------------------------------------------------------------------===//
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

// DUT
#include "peejay/rules/non_terminal_rule.hpp"
#include "peejay/rules/skip_rule.hpp"

// Standard library
#include <cstddef>
#include <string_view>
#include <system_error>
#include <tuple>

// Google test
#include <gtest/gtest.h>

using namespace std::string_view_literals;

namespace {

using policies = peejay::default_policies;
using peejay::rules::error;
using peejay::rules::skip_rule;
using peejay::rules::skipped_value;
using test_context_base = peejay::rules::context_base<policies>;

template <std::size_t Depth> struct depth_policies : peejay::default_policies {
  static constexpr std::size_t max_stack_depth = Depth;
};

/// Parses \p src using a stack holding a single rule of type \p Rule which writes to \p out.
template <typename Rule, typename T> std::error_code parse(std::u8string_view const src, T* const out) {
  peejay::rules::context<typename Rule::policies, Rule> context{out};
  auto parser = context.make_parser();
  parser.input(src).eof();
  return parser.last_error();
}

// A successful parse leaves an empty error code rather than one holding peejay::error::none.
std::error_code expected(peejay::error const err) {
  return err == peejay::error::none ? std::error_code{} : make_error_code(err);
}

// skip_rule never pushes another rule, so a context needs room for just one of them.
static_assert(peejay::rules::context<policies, skip_rule<policies>>::stack_bytes == sizeof(skip_rule<policies>));

// A skip_rule can be created and destroyed during constant evaluation.
static_assert(std::string_view{skip_rule<policies>{}.name()} == "skip");

struct point {
  policies::integer_type x = 0;
  policies::integer_type y = 0;
};

// A point which skips the values of any keys other than "x" and "y". skip_rule is one of object_rule's children, so
// this class does not need to declare its own.
class skipping_point_rule final : public peejay::rules::object_rule<policies, 2> {
public:
  using value_type = point;

  explicit skipping_point_rule(point* const pt) { this->set_properties({{u8"x"sv, {&pt->x}}, {u8"y"sv, {&pt->y}}}); }

private:
  std::error_code unknown_key(test_context_base* const context, std::u8string_view const) override {
    return this->push<skip_rule<policies>>(this, context);
  }
};

// A point with an optional "comment" property whose value is skipped.
class commented_point_rule final : public peejay::rules::object_rule<policies, 2, 1, skip_rule<policies>> {
public:
  using value_type = point;

  explicit commented_point_rule(point* const pt) {
    this->set_properties({{u8"x"sv, {&pt->x}}, {u8"y"sv, {&pt->y}}}, {{u8"comment"sv, {&comment_}}});
  }

private:
  skipped_value comment_;
};

// NOLINTNEXTLINE
TEST(SkipRule, Name) {
  skipped_value v;
  EXPECT_STREQ(skip_rule<policies>{&v}.name(), "skip");
}

class SkipRuleRoot : public testing::TestWithParam<std::u8string_view> {};

// NOLINTNEXTLINE
TEST_P(SkipRuleRoot, Parse) {
  skipped_value v;
  EXPECT_FALSE(parse<skip_rule<policies>>(GetParam(), &v));
}

INSTANTIATE_TEST_SUITE_P(SkipRuleRoot, SkipRuleRoot,
                         testing::Values(u8"1"sv, u8"-1.5"sv, u8R"("s")"sv, u8"true"sv, u8"false"sv, u8"null"sv,
                                         u8"[]"sv, u8"{}"sv, u8"[1]"sv, u8R"({"a":1})"sv,
                                         u8R"([1,[2,{"a":[3,{}]}],"x",null])"sv,
                                         u8R"({"a":{"b":[null,{}]},"c":1,"":[]})"sv));

// NOLINTNEXTLINE
TEST(SkipRule, ErrorInSkippedValue) {
  skipped_value v;
  EXPECT_EQ(parse<skip_rule<policies>>(u8R"({"a":[1,}])"sv, &v), make_error_code(peejay::error::expected_token));
}

class SkipRuleDepth : public testing::TestWithParam<std::tuple<std::u8string_view, peejay::error>> {};

// NOLINTNEXTLINE
TEST_P(SkipRuleDepth, Parse) {
  auto const& [src, err] = GetParam();
  skipped_value v;
  EXPECT_EQ((parse<skip_rule<depth_policies<3>>>(src, &v)), expected(err));
}

INSTANTIATE_TEST_SUITE_P(SkipRuleDepth, SkipRuleDepth,
                         testing::Values(std::make_tuple(u8"[[1]]"sv, peejay::error::none),
                                         std::make_tuple(u8R"([{"a":{}}])"sv, peejay::error::none),
                                         std::make_tuple(u8"[[[1]]]"sv, peejay::error::nesting_too_deep),
                                         std::make_tuple(u8R"({"a":[{"b":1}]})"sv, peejay::error::nesting_too_deep)));

// NOLINTNEXTLINE
TEST(SkipRule, UnknownKeysSkipped) {
  point pt;
  EXPECT_FALSE(parse<skipping_point_rule>(u8R"({"a":1,"x":1,"b":{"c":[1,{"d":null}]},"y":2,"e":[]})"sv, &pt));
  EXPECT_EQ(pt.x, 1);
  EXPECT_EQ(pt.y, 2);
}

// NOLINTNEXTLINE
TEST(SkipRule, UnknownKeysDoNotCountAsRequired) {
  point pt;
  EXPECT_EQ(parse<skipping_point_rule>(u8R"({"x":1,"z":2})"sv, &pt), make_error_code(error::incomplete_object));
}

// NOLINTNEXTLINE
TEST(SkipRule, PropertySkipped) {
  point pt;
  EXPECT_FALSE(parse<commented_point_rule>(u8R"({"x":1,"comment":["one",{"two":2}],"y":2})"sv, &pt));
  EXPECT_EQ(pt.x, 1);
  EXPECT_EQ(pt.y, 2);
}

// NOLINTNEXTLINE
TEST(SkipRule, PropertyAbsent) {
  point pt;
  EXPECT_FALSE(parse<commented_point_rule>(u8R"({"x":1,"y":2})"sv, &pt));
  EXPECT_EQ(pt.x, 1);
  EXPECT_EQ(pt.y, 2);
}

}  // end anonymous namespace
