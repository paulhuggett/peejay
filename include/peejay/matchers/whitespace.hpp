//===- include/peejay/matchers/whitespace.hpp -------------*- mode: C++ -*-===//
//*           _     _ _                                  *
//* __      _| |__ (_) |_ ___  ___ _ __   __ _  ___ ___  *
//* \ \ /\ / / '_ \| | __/ _ \/ __| '_ \ / _` |/ __/ _ \ *
//*  \ V  V /| | | | | ||  __/\__ \ |_) | (_| | (_|  __/ *
//*   \_/\_/ |_| |_|_|\__\___||___/ .__/ \__,_|\___\___| *
//*                               |_|                    *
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
/// \file whitespace.hpp
/// \brief Provides the matcher for whitespace.
#ifndef PEEJAY_MATCHERS_WHITESPACE_HPP
#define PEEJAY_MATCHERS_WHITESPACE_HPP

#include "peejay/concepts.hpp"

#ifndef PEEJAY_DETAILS_PARSER_HPP
#include "peejay/parser.hpp"
#endif
#ifndef PEEJAY_DETAILS_STATES_HPP
#include "peejay/details/states.hpp"
#endif

namespace peejay::details {

/// Matches a run of whitespace. Line endings (LF, CR, or CR/LF) advance the parser's line number.
///
/// If the policy enables comments, JSON-C style comments (`//` to the end of the line and `/* ... */`) are treated as
/// whitespace. Otherwise, the code which handles them is not compiled.
///
/// \tparam Backend  The parser backend type.
template <backend Backend> class whitespace_matcher {
public:
  /// The type of the owning parser.
  using parser_type = parser<Backend>;

  /// If \p code_unit is a whitespace character (or a slash which may begin a comment, if comments are enabled),
  /// pushes a whitespace matcher onto the parse stack.
  ///
  /// \param p  The owning parser instance.
  /// \param code_unit  A UTF-8 code unit from the input.
  /// \returns True if \p code_unit is whitespace and a whitespace matcher was pushed, false otherwise.
  static bool whitespace(parser_type& p, char8_t const code_unit) {
    if constexpr (comments) {
      if (code_unit == '/') {
        // This may be the start of a comment.
        p.push_whitespace_matcher();
        return true;
      }
    }
    if (code_unit == ' ' || code_unit == '\t' || code_unit == '\n' || code_unit == '\r') {
      p.push_whitespace_matcher();
      return true;
    }
    return false;
  }

  /// Consumes a code unit.
  ///
  /// \param parser  The owning parser instance.
  /// \param code_unit  A UTF-8 code unit from the input.
  /// \returns True if \p code_unit was consumed, false if it should be passed to the matcher which is now on top
  ///   of the parse stack.
  static bool consume(parser_type& parser, char8_t code_unit) {
    switch (parser.get_state()) {
      // Handles the LF part of a Windows-style CR/LF pair.
    case state::whitespace_crlf:
      if (whitespace_matcher::crlf(parser, code_unit)) {
        return true;
      }
      [[fallthrough]];
    case state::whitespace_start: return whitespace_matcher::body(parser, code_unit);
    default:
      if constexpr (comments) {
        return whitespace_matcher::comment(parser, code_unit);
      } else {
        unreachable();
      }
      break;
    }
  }

  /// Signals the end of the input. If the input ended part-way through a comment, an error is raised. The matcher is
  /// popped from the parse stack.
  /// \param parser  The owning parser instance.
  static void eof(parser_type &parser) {
    if constexpr (comments) {
      switch (parser.get_state()) {
      // A slash which did not begin a comment or an unterminated multi-line comment.
      case state::whitespace_comment_start:
      case state::whitespace_multi_line_comment:
      case state::whitespace_multi_line_comment_star:
      case state::whitespace_multi_line_comment_crlf: parser.set_error_and_pop(error::expected_token); return;
      default: break;
      }
    }
    parser.pop();
  }

private:
  /// True if the policy enables JSON-C style comments.
  static constexpr bool comments = comments_enabled<typename parser_type::policies>();

  /// Processes a single code unit. Whitespace is consumed; any other code unit causes the matcher to be popped.
  ///
  /// \param parser  The owning parser instance.
  /// \param code_unit  A UTF-8 code unit from the input.
  /// \returns True if \p code_unit was consumed, false otherwise.
  static bool body(parser_type& parser, char8_t const code_unit) {
    switch (code_unit) {
    case ' ':
    case '\t': break;
    case '\n': parser.advance_row(); break;
    case '\r':
      parser.advance_row();
      parser.set_state(state::whitespace_crlf);
      break;
    default:
      if constexpr (comments) {
        if (code_unit == '/') {
          // This may be the start of a comment.
          parser.set_state(state::whitespace_comment_start);
          break;
        }
      }
      // Stop, pop this matcher, and retry with the same character.
      parser.pop();
      return false;
    }
    return true;  // Consume this character.
  }

  /// Processes a single code unit when the matcher is in one of the comment states. Used only if comments are
  /// enabled.
  ///
  /// \param parser  The owning parser instance.
  /// \param code_unit  A UTF-8 code unit from the input.
  /// \returns True if \p code_unit was consumed, false otherwise.
  static bool comment(parser_type& parser, char8_t const code_unit)
    requires(comments)
  {
    switch (parser.get_state()) {
    case state::whitespace_comment_start:
      // We've seen a slash. It must be followed by a second slash or an asterisk to start a comment.
      switch (code_unit) {
      case '/': parser.set_state(state::whitespace_single_line_comment); break;
      case '*': parser.set_state(state::whitespace_multi_line_comment); break;
      default: return parser.set_error_and_pop(error::expected_token);
      }
      return true;

    case state::whitespace_single_line_comment:
      if (code_unit == '\n' || code_unit == '\r') {
        // The end of the comment. Return to normal whitespace processing which will handle the line ending.
        parser.set_state(state::whitespace_start);
        return whitespace_matcher::body(parser, code_unit);
      }
      return true;  // Consume the body of the comment.

    case state::whitespace_multi_line_comment_star:
      if (code_unit == '/') {
        parser.set_state(state::whitespace_start);  // The end of the comment.
        return true;
      }
      parser.set_state(state::whitespace_multi_line_comment);
      return whitespace_matcher::multi_line_comment(parser, code_unit);

    case state::whitespace_multi_line_comment_crlf:
      // Handles the LF part of a Windows-style CR/LF pair.
      parser.set_state(state::whitespace_multi_line_comment);
      if (code_unit == '\n') {
        return true;
      }
      return whitespace_matcher::multi_line_comment(parser, code_unit);

    case state::whitespace_multi_line_comment: return whitespace_matcher::multi_line_comment(parser, code_unit);
    default: unreachable(); break;  // LCOV_EXCL_LINE: comment() is only called for the comment states.
    }
  }

  /// Processes a single code unit within the body of a multi-line comment. All code units are consumed: an asterisk
  /// may introduce the end of the comment and line endings advance the parser's line number. Used only if comments
  /// are enabled.
  ///
  /// \param parser  The owning parser instance.
  /// \param code_unit  A UTF-8 code unit from the input.
  /// \returns True.
  static bool multi_line_comment(parser_type& parser, char8_t const code_unit)
    requires(comments)
  {
    switch (code_unit) {
    case '*': parser.set_state(state::whitespace_multi_line_comment_star); break;
    case '\n': parser.advance_row(); break;
    case '\r':
      parser.advance_row();
      parser.set_state(state::whitespace_multi_line_comment_crlf);
      break;
    default: break;
    }
    return true;
  }

  /// Processes the character following a CR. If it is LF, it completes a Windows-style CR/LF pair and is
  /// consumed without advancing the line number a second time.
  ///
  /// \param parser  The owning parser instance.
  /// \param code_unit  A UTF-8 code unit from the input.
  /// \returns True if \p code_unit was LF and has been consumed, false otherwise.
  static bool crlf(parser_type& parser, char8_t const code_unit) {
    parser.set_state(state::whitespace_start);
    return code_unit == '\n';
  }
};

/// If \p code_unit is a whitespace character, pushes a whitespace matcher onto the parse stack.
///
/// \tparam Backend  The parser backend type.
/// \param p  The owning parser instance.
/// \param code_unit  A UTF-8 code unit from the input.
/// \returns True if \p code_unit is whitespace and a whitespace matcher was pushed, false otherwise.
template <backend Backend> bool whitespace(parser<Backend>& p, char8_t const code_unit) {
  return whitespace_matcher<Backend>::whitespace(p, code_unit);
}

}  // end namespace peejay::details

#endif  // PEEJAY_MATCHERS_WHITESPACE_HPP
