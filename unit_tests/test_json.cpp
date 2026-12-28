//===- unit_tests/test_json.cpp -------------------------------------------===//
//*    _                  *
//*   (_)___  ___  _ __   *
//*   | / __|/ _ \| '_ \  *
//*   | \__ \ (_) | | | | *
//*  _/ |___/\___/|_| |_| *
//* |__/                  *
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
// This file is a modified version of unittests/json/test_json.cpp
// from the pstore project (https://github.com/SNSystems/sn-pstore), which is
// under the Apache License v2.0 with LLVM Exceptions.
//
// Copyright (c) 2017-2021 by Sony Interactive Entertainment, Inc.
//
// SPDX-License-Identifier: MIT AND Apache-2.0 WITH LLVM-exception
//===----------------------------------------------------------------------===//
#include "callbacks.hpp"
#include "peejay/json.hpp"
#include "peejay/null.hpp"

using namespace std::string_literals;
using namespace std::string_view_literals;
using testing::StrictMock;

using coord = peejay::coord<true>;
using peejay::null;
using peejay::parser;

namespace {

struct Json : testing::Test {
  std::u8string const cr = u8"\r"s;
  std::u8string const lf = u8"\n"s;
  std::u8string const crlf = cr + lf;
  std::u8string const keyword = u8"null"s;
  unsigned const xord = static_cast<unsigned>(keyword.length()) + 1U;
};

template <std::size_t StackDepth> struct stack_depth_policies : peejay::default_policies {
  static constexpr std::size_t max_stack_depth = StackDepth;
};
static_assert(!peejay::policies<stack_depth_policies<0>>);
static_assert(peejay::policies<stack_depth_policies<1>>);
static_assert(peejay::policies<stack_depth_policies<2>>);

}  // end anonymous namespace

// NOLINTNEXTLINE
TEST_F(Json, Empty) {
  parser p{json_out_callbacks{}};
  input(p, u8""sv).eof();
  EXPECT_EQ(p.last_error(), make_error_code(peejay::error::expected_token))
      << "Real error was: " << p.last_error().message();
  EXPECT_EQ(p.pos(), (coord{.line = 1U}));
}

// NOLINTNEXTLINE
TEST_F(Json, JustEof) {
  parser p{json_out_callbacks{}};
  p.eof();
  EXPECT_EQ(p.last_error(), make_error_code(peejay::error::expected_token))
      << "Real error was: " << p.last_error().message();
  EXPECT_EQ(p.pos(), (coord{.line = 1U}));
}

// NOLINTNEXTLINE
TEST_F(Json, NoEof) {
  parser p{json_out_callbacks{}};
  input(p, u8"[ 8"sv);
  // There shouldn't yet be an error because we haven't told the parser that this is the end.
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
  EXPECT_EQ(p.pos(), (coord{.line = 1U}));
}

// NOLINTNEXTLINE
TEST_F(Json, StringInput) {
  parser p{json_out_callbacks{}};
  std::u8string const res = input(p, keyword).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
  EXPECT_EQ(res, keyword);
  EXPECT_EQ(p.pos(), (coord{.line = 1U}));
  EXPECT_EQ(p.input_pos(), (coord{.line = 1U}));
}

// NOLINTNEXTLINE
TEST_F(Json, LeadingWhitespace) {
  parser p{json_out_callbacks{}};
  std::u8string const res = input(p, u8"   \t    null"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
  EXPECT_EQ(res, u8"null");
}

// NOLINTNEXTLINE
TEST_F(Json, POSIXLeadingLineEndings) {
  parser p{json_out_callbacks{}};
  input(p, lf + lf + keyword);
  std::u8string const res = p.eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
  EXPECT_EQ(res, keyword);
}

// NOLINTNEXTLINE
TEST_F(Json, ClassicMacLeadingLineEndings) {
  parser p{json_out_callbacks{}};
  input(p, cr + cr + keyword);  // MacOS Classic line endings
  std::u8string const res = p.eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
  EXPECT_EQ(res, keyword);
}

// NOLINTNEXTLINE
TEST_F(Json, CrLfLeadingLineEndings) {
  parser p{json_out_callbacks{}};
  input(p, crlf + crlf + keyword);  // Windows-style CRLF
  std::u8string const res = p.eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
  EXPECT_EQ(res, keyword);
}

// NOLINTNEXTLINE
TEST_F(Json, BadLeadingLineEndings) {
  parser p{json_out_callbacks{}};
  // Nobody's line-endings. Each counts as a new line. Note that the middle
  // cr+lf pair will match a single Windows crlf.
  std::u8string const res = input(p, lf + cr + lf + cr + keyword).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
  EXPECT_EQ(res, keyword);
}

// NOLINTNEXTLINE
TEST_F(Json, MixedLeadingLineEndings) {
  parser p{json_out_callbacks{}};
  // A groovy mixture of line-ending characters.
  input(p, lf + lf + crlf + cr + keyword);
  std::u8string const res = p.eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
  EXPECT_EQ(res, keyword);
}

// NOLINTNEXTLINE
TEST_F(Json, Null) {
  StrictMock<mock_json_callbacks<peejay::default_policies>> callbacks;
  callbacks_proxy proxy{callbacks};
  EXPECT_CALL(callbacks, null_value()).Times(1);

  parser p{proxy};
  input(p, u8" null "sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Json, Move) {
  // Move to a new parser instance ('p2') from 'p' and make sure that 'p2' is
  // usable.
  auto p1 = parser<null<peejay::default_policies>>{};
  auto p2 = std::move(p1);
  input(p2, u8"null"sv).eof();
  EXPECT_FALSE(p2.has_error()) << "Real error was: " << p2.last_error().message();
  EXPECT_EQ(p2.pos(), (coord{.line = 1U}));
  EXPECT_EQ(p2.input_pos(), (coord{.line = 1U}));
}

// NOLINTNEXTLINE
TEST_F(Json, Move2) {
  // Move to a new parser instance ('p2') from 'p' and make sure that 'p2' is
  // usable.
  auto p1 = std::make_unique<parser<null<peejay::default_policies>>>();
  input(*p1, u8"[[1"sv);
  auto p2 = std::move(*p1);
  p1.reset();
  input(p2, u8"]]"sv).eof();
  EXPECT_FALSE(p2.has_error()) << "Real error was: " << p2.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Json, MoveAssign) {
  // Move to a new parser instance ('p2') from 'p' and make sure that 'p2' is
  // usable.
  auto p1 = parser<null<peejay::default_policies>>{};
  parser<null<peejay::default_policies>> p2;
  p2 = std::move(p1);
  input(p2, u8"null"sv).eof();
  EXPECT_FALSE(p2.has_error()) << "Real error was: " << p2.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Json, MoveAssign2) {
  // Move to a new parser instance ('p2') from 'p' and make sure that 'p2' is
  // usable.
  auto p1 = std::make_unique<parser<null<peejay::default_policies>>>();
  input(*p1, u8"[[1"sv);
  parser<null<peejay::default_policies>> p2;
  p2 = std::move(*p1);
  p1.reset();
  input(p2, u8"]]"sv).eof();
  EXPECT_FALSE(p2.has_error()) << "Real error was: " << p2.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Json, TwoKeywords) {
  parser p{json_out_callbacks{}};
  input(p, u8" true false "sv);
  EXPECT_EQ(p.last_error(), make_error_code(peejay::error::unexpected_extra_input))
      << "Real error was: " << p.last_error().message();
}

class BadKeyword : public testing::TestWithParam<std::tuple<std::u8string_view, peejay::error>> {};

TEST_P(BadKeyword, Fails) {
  auto const& [src, err] = GetParam();
  ASSERT_NE(err, peejay::error::none);
  parser p{json_out_callbacks{}};
  std::u8string const res = p.input(src).eof();
  EXPECT_EQ(p.last_error(), err) << "Real error was: " << p.last_error().message();
}

TEST_P(BadKeyword, FailsOneCUAtATime) {
  auto const& [src, err] = GetParam();
  ASSERT_NE(err, peejay::error::none);
  parser p{json_out_callbacks{}};
  for (auto c: src) {
    p.input(std::ranges::subrange{&c, &c + 1});
  }
  std::u8string const res = p.eof();
  EXPECT_EQ(p.last_error(), err) << "Real error was: " << p.last_error().message();
}

INSTANTIATE_TEST_SUITE_P(BadKeyword, BadKeyword,
                         testing::Values(std::make_tuple(u8"nu"sv, peejay::error::unrecognized_token),
                                         std::make_tuple(u8"bad"sv, peejay::error::expected_token),
                                         std::make_tuple(u8"fal"sv, peejay::error::unrecognized_token),
                                         std::make_tuple(u8"falsehood"sv, peejay::error::unexpected_extra_input)));

TEST(ErrorCategory, None) {
  EXPECT_NE(peejay::error_category{}.name(), nullptr);
  EXPECT_GT(peejay::error_category{}.message(-1).length(), 0);
}
TEST(ErrorCategory, Message) {
#if PEEJAY_MINIMAL_ERROR_MESSAGES
  EXPECT_EQ(make_error_code(peejay::error::none).message(), "0");
  EXPECT_EQ(make_error_code(peejay::error::string_too_long).message(), "15");
  EXPECT_EQ(peejay::error_category{}.message(-1), "-1");
#else
  EXPECT_EQ(make_error_code(peejay::error::none).message(), "none");
  EXPECT_EQ(make_error_code(peejay::error::string_too_long).message(), "string too long");
  EXPECT_EQ(make_error_code(peejay::error::ill_formed_input).message(), "ill-formed input");
  EXPECT_EQ(peejay::error_category{}.message(-1), "unknown PJ error code");
#endif
}
