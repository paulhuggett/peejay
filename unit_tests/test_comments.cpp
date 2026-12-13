//===- unit_tests/test_comments.cpp ---------------------------------------===//
//*                                           _        *
//*   ___ ___  _ __ ___  _ __ ___   ___ _ __ | |_ ___  *
//*  / __/ _ \| '_ ` _ \| '_ ` _ \ / _ \ '_ \| __/ __| *
//* | (_| (_) | | | | | | | | | | |  __/ | | | |_\__ \ *
//*  \___\___/|_| |_| |_|_| |_| |_|\___|_| |_|\__|___/ *
//*                                                    *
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
#include <string>
#include <string_view>
#include <tuple>

#include "callbacks.hpp"
#include "peejay/json.hpp"
#include "peejay/null.hpp"

using namespace std::string_view_literals;

using peejay::error;
using peejay::parser;

namespace {

struct comment_policies : peejay::default_policies {
  static constexpr bool comments = true;
};
struct comment_no_pos_policies : comment_policies {
  static constexpr bool pos_tracking = false;
};
// A policy which does not inherit from default_policies and so has no comments member.
struct no_comments_member_policies {
  static constexpr std::size_t max_length = 8;
  static constexpr std::size_t max_stack_depth = 2;
  static constexpr bool pos_tracking = false;
  using float_type = peejay::no_float_type;
  using integer_type = int;
};
struct int_comments_policies : peejay::default_policies {
  static constexpr int comments = 1;
};

static_assert(peejay::policies<comment_policies>);
static_assert(peejay::policies<no_comments_member_policies>);
static_assert(!peejay::policies<int_comments_policies>);
static_assert(!peejay::details::comments_enabled<peejay::default_policies>());
static_assert(!peejay::details::comments_enabled<no_comments_member_policies>());
static_assert(peejay::details::comments_enabled<comment_policies>());

using comment_out_callbacks = basic_json_out_callbacks<comment_policies>;

}  // end anonymous namespace

// Input that is accepted when comments are enabled.
class CommentsGood : public testing::TestWithParam<std::tuple<std::u8string_view, std::u8string_view>> {};

// NOLINTNEXTLINE
TEST_P(CommentsGood, Parses) {
  auto const& [src, expected] = GetParam();
  parser p{comment_out_callbacks{}};
  std::u8string const res = p.input(src).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
  EXPECT_EQ(res, expected);
}

// NOLINTNEXTLINE
INSTANTIATE_TEST_SUITE_P(
    CommentsGood, CommentsGood,
    testing::Values(std::make_tuple(u8"// c\nnull"sv, u8"null"sv),          // single-line before a value
                    std::make_tuple(u8"/* c */null"sv, u8"null"sv),          // multi-line before a value
                    std::make_tuple(u8" /* c */ null"sv, u8"null"sv),        // comment after whitespace
                    std::make_tuple(u8"null// c"sv, u8"null"sv),             // input ends in a single-line comment
                    std::make_tuple(u8"null//"sv, u8"null"sv),               // empty single-line comment at the end
                    std::make_tuple(u8"null/* c */"sv, u8"null"sv),          // multi-line after a value
                    std::make_tuple(u8"/**/null"sv, u8"null"sv),             // empty multi-line comment
                    std::make_tuple(u8"/***/null"sv, u8"null"sv),            // asterisk then end
                    std::make_tuple(u8"/* a **/null"sv, u8"null"sv),         // two asterisks before the slash
                    std::make_tuple(u8"/* a * b */null"sv, u8"null"sv),      // a lone asterisk
                    std::make_tuple(u8"/* a / b */null"sv, u8"null"sv),      // a lone slash
                    std::make_tuple(u8"/*/ */null"sv, u8"null"sv),           // a slash after the opener doesn't end it
                    std::make_tuple(u8"/* // */null"sv, u8"null"sv),         // single-line opener in multi-line
                    std::make_tuple(u8"// /* \nnull"sv, u8"null"sv),         // multi-line opener in single-line
                    std::make_tuple(u8"/* /* */null"sv, u8"null"sv),         // comments do not nest
                    std::make_tuple(u8"/*a*//*b*/null"sv, u8"null"sv),       // adjacent comments
                    std::make_tuple(u8"//a\n//b\nnull"sv, u8"null"sv),       // consecutive single-line comments
                    std::make_tuple(u8"true/**/"sv, u8"true"sv),             // after a keyword
                    std::make_tuple(u8"1/**/"sv, u8"1"sv),                   // after a number
                    std::make_tuple(u8"1//"sv, u8"1"sv),                     // after a number
                    std::make_tuple(u8"\"s\"/**/"sv, u8"\"s\""sv),          // after a string
                    std::make_tuple(u8"\"/**/\""sv, u8"\"/**/\""sv),        // not a comment inside a string
                    std::make_tuple(u8"[/*a*/1/*b*/,/*c*/2/*d*/]"sv, u8"[ 1 2 ]"sv),
                    std::make_tuple(u8"[//a\n1//b\n,//c\n2//d\n]"sv, u8"[ 1 2 ]"sv),
                    std::make_tuple(u8"[/**/]"sv, u8"[ ]"sv),
                    std::make_tuple(u8"{/*a*/\"k\"/*b*/:/*c*/1/*d*/,/*e*/\"l\":2/*f*/}"sv, u8"{ \"k\" 1 \"l\" 2 }"sv),
                    std::make_tuple(u8"{/**/}"sv, u8"{ }"sv)));

// Input that is rejected when comments are enabled.
class CommentsBad : public testing::TestWithParam<std::tuple<std::u8string_view, error>> {};

// NOLINTNEXTLINE
TEST_P(CommentsBad, Fails) {
  auto const& [src, err] = GetParam();
  parser p{comment_out_callbacks{}};
  std::u8string const res = p.input(src).eof();
  EXPECT_EQ(p.last_error(), err) << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
INSTANTIATE_TEST_SUITE_P(
    CommentsBad, CommentsBad,
    testing::Values(std::make_tuple(u8"/"sv, error::expected_token),                    // ends after a slash
                    std::make_tuple(u8"null /"sv, error::expected_token),               // ends after a slash
                    std::make_tuple(u8"/x null"sv, error::expected_token),              // slash then other
                    std::make_tuple(u8"null /x"sv, error::expected_token),              // slash then other
                    std::make_tuple(u8"[1 /x]"sv, error::expected_token),               // slash then other
                    std::make_tuple(u8"null /* x"sv, error::expected_token),            // ends in the body
                    std::make_tuple(u8"null /* x *"sv, error::expected_token),          // ends after an asterisk
                    std::make_tuple(u8"null /* x \r"sv, error::expected_token),         // ends after a CR
                    std::make_tuple(u8"null /*/"sv, error::expected_token),             // slash after opener
                    std::make_tuple(u8"/**/"sv, error::expected_token),                 // a comment is not a value
                    std::make_tuple(u8"null /* x */ 1"sv, error::unexpected_extra_input),
                    std::make_tuple(u8"[1 /**/ 2]"sv, error::expected_array_member)));

// Comments are rejected by default.
class CommentsDisabled : public testing::TestWithParam<std::tuple<std::u8string_view, error>> {};

// NOLINTNEXTLINE
TEST_P(CommentsDisabled, Fails) {
  auto const& [src, err] = GetParam();
  parser p{json_out_callbacks{}};
  std::u8string const res = p.input(src).eof();
  EXPECT_EQ(p.last_error(), err) << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
INSTANTIATE_TEST_SUITE_P(CommentsDisabled, CommentsDisabled,
                         testing::Values(std::make_tuple(u8"// x\nnull"sv, error::expected_token),
                                         std::make_tuple(u8"/**/null"sv, error::expected_token),
                                         std::make_tuple(u8"null// x"sv, error::unexpected_extra_input),
                                         std::make_tuple(u8"null /**/"sv, error::unexpected_extra_input),
                                         std::make_tuple(u8"[1/**/]"sv, error::expected_array_member),
                                         std::make_tuple(u8"{/**/}"sv, error::expected_object_key)));

// The following cases are adapted from the comment-related tests of Microsoft's node-jsonc-parser
// (https://github.com/microsoft/node-jsonc-parser, src/test/json.test.ts; MIT license). Inputs which are not a
// complete JSON document there are given a value here so that the comment itself is what is being tested.

// NOLINTNEXTLINE
INSTANTIATE_TEST_SUITE_P(
    NodeJsoncParser, CommentsGood,
    testing::Values(
        std::make_tuple(u8"null// this is a comment"sv, u8"null"sv),
        std::make_tuple(u8"null// this is a comment\n"sv, u8"null"sv),
        std::make_tuple(u8"null/* this is a comment*/"sv, u8"null"sv),
        std::make_tuple(u8"null/* this is a \r\ncomment*/"sv, u8"null"sv),
        std::make_tuple(u8"null/* this is a \ncomment*/"sv, u8"null"sv),
        std::make_tuple(u8"false//hello"sv, u8"false"sv),
        std::make_tuple(u8"1.2E-3 // comment"sv, u8"0.001200"sv),
        std::make_tuple(u8"{ \"foo\": /*hello*/true }"sv, u8"{ \"foo\" true }"sv),
        std::make_tuple(
            u8"{ \"lineComment\": \"//\", \"blockComment\": [\"/*\", \"*/\"], "
            u8"\"brackets\": [ [\"{\", \"}\"], [\"[\", \"]\"], [\"(\", \")\"] ] }"sv,
            u8"{ \"lineComment\" \"//\" \"blockComment\" [ \"/*\" \"*/\" ] "
            u8"\"brackets\" [ [ \"{\" \"}\" ] [ \"[\" \"]\" ] [ \"(\" \")\" ] ] }"sv),
        std::make_tuple(u8"/* g */ { \"foo\": //f\n\"bar\" }"sv, u8"{ \"foo\" \"bar\" }"sv),
        std::make_tuple(u8"/* g\r\n */ { \"foo\": //f\n\"bar\" }"sv, u8"{ \"foo\" \"bar\" }"sv)));

// NOLINTNEXTLINE
INSTANTIATE_TEST_SUITE_P(NodeJsoncParser, CommentsBad,
                         testing::Values(std::make_tuple(u8"null /* this is a"sv, error::expected_token),
                                         std::make_tuple(u8"null /* this is a \ncomment"sv, error::expected_token),
                                         std::make_tuple(u8"/ ttt"sv, error::expected_token),
                                         std::make_tuple(u8"null / ttt"sv, error::expected_token)));

// NOLINTNEXTLINE
INSTANTIATE_TEST_SUITE_P(NodeJsoncParser, CommentsDisabled,
                         testing::Values(std::make_tuple(u8"{ \"foo\": /*comment*/ true }"sv, error::expected_token),
                                         std::make_tuple(u8"/* g\n */ { \"foo\": //f\n\"bar\"\n}"sv,
                                                         error::expected_token)));

// Line endings within comments advance the line number.
class CommentsLines : public testing::TestWithParam<std::tuple<std::u8string_view, unsigned>> {};

// NOLINTNEXTLINE
TEST_P(CommentsLines, Position) {
  auto const& [src, line] = GetParam();
  parser p{comment_out_callbacks{}};
  std::u8string const res = p.input(src).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
  EXPECT_EQ(res, u8"null");
  EXPECT_EQ(p.pos(), (peejay::coord<true>{.line = line}));
}

// NOLINTNEXTLINE
INSTANTIATE_TEST_SUITE_P(CommentsLines, CommentsLines,
                         testing::Values(std::make_tuple(u8"//\nnull"sv, 2U),         // LF ends a line comment
                                         std::make_tuple(u8"//\rnull"sv, 2U),          // CR ends a line comment
                                         std::make_tuple(u8"//\r\nnull"sv, 2U),        // CR/LF ends a line comment
                                         std::make_tuple(u8"/*\n*/null"sv, 2U),        // LF in a multi-line comment
                                         std::make_tuple(u8"/*\r*/null"sv, 2U),        // CR then asterisk
                                         std::make_tuple(u8"/*\r\n*/null"sv, 2U),      // CR/LF
                                         std::make_tuple(u8"/*\r\r*/null"sv, 3U),      // CR then CR
                                         std::make_tuple(u8"/*\r\r\n*/null"sv, 3U),    // CR then CR/LF
                                         std::make_tuple(u8"/*\rx\n*/null"sv, 3U),     // CR then other
                                         std::make_tuple(u8"/* *\n*/null"sv, 2U),      // asterisk then LF
                                         std::make_tuple(u8"/*\n\r\n\r*/\nnull"sv, 5U)));

// NOLINTNEXTLINE
TEST(Comments, OneCodeUnitAtATime) {
  parser p{comment_out_callbacks{}};
  for (char8_t const c : u8"[/*a*/1,//b\r\n2]"sv) {
    p.input(std::ranges::subrange{&c, &c + 1});
  }
  std::u8string const res = p.eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
  EXPECT_EQ(res, u8"[ 1 2 ]");
  EXPECT_EQ(p.pos(), (peejay::coord<true>{.line = 2U}));
}

// NOLINTNEXTLINE
TEST(Comments, NoPosTracking) {
  parser p{peejay::null<comment_no_pos_policies>{}};
  p.input(u8"/*\r\n*/ 1 //\n"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}
