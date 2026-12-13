//===- include/peejay/concepts.hpp ------------------------*- mode: C++ -*-===//
//*                                 _        *
//*   ___ ___  _ __   ___ ___ _ __ | |_ ___  *
//*  / __/ _ \| '_ \ / __/ _ \ '_ \| __/ __| *
//* | (_| (_) | | | | (_|  __/ |_) | |_\__ \ *
//*  \___\___/|_| |_|\___\___| .__/ \__|___/ *
//*                          |_|             *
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
/// \file concepts.hpp
/// \brief Defines the concepts that describe the PJ JSON parser's policy and backend types.
#ifndef PEEJAY_CONCEPTS_HPP
#define PEEJAY_CONCEPTS_HPP

#include <concepts>
#include <string_view>
#include <system_error>
#include <type_traits>

#include "peejay/details/type_list.hpp"

namespace peejay {

/// A type used to indicate that floating point support is not enabled.
struct no_float_type {};

/// The concept no_float<T> is satisfied if T is no_float_type.
template <typename T>
concept no_float = std::same_as<T, no_float_type>;

/// The concept character<T> is satisfied if T is one of the built-in character types that could be used to store UTF-8
/// encoded text. char8_t is the preferred type, but plain char and its variants are allowed to support code that
/// requires them.
template <typename T>
concept character = type_list::has_type_v<type_list::type_list<char8_t, char, signed char, unsigned char>, T>;

/// \brief The concept policies<Policies> is satisfied by a type which describes the compile-time configuration of the
///   parser.
///
/// A policies type must provide:
/// - `max_length`: an unsigned integral value giving the maximum length of a string in the input.
/// - `max_stack_depth`: an integral value giving the maximum nesting depth of values in the input. The top-level
///   value is at depth 1 and a value inside an array or object is one deeper than its container. Whitespace never
///   counts. It must be at least 1.
/// - `pos_tracking`: a bool which enables tracking of the line number in the input.
/// - `float_type`: a floating-point type, or no_float_type to disable floating-point support.
/// - `integer_type`: a signed integral type.
/// - `max_significant_digits` (optional): an unsigned integral value giving the number of significant digits of a
///   number that are retained by the parser.
/// - `comments` (optional): a bool which, if true, enables JSON-C style comments (`//` line comments and C-style
///   block comments) wherever whitespace is permitted. If absent, comments are not accepted.
///
/// See peejay::default_policies for an example.
template <typename Policies>
concept policies = requires(Policies &&p) {
  /// The maximum length of a string allowed in the JSON input. A buffer of this size is allocated within the parser
  /// instance.
  requires std::unsigned_integral<decltype(p.max_length)>;

  /// The maximum nesting depth of values in the input (the top-level value is at depth 1). This should be given a
  /// value sufficient for any reasonable input. The setting controls the memory required for the parse stack.
  requires std::integral<decltype(p.max_stack_depth)>;
  requires(std::remove_cvref_t<Policies>::max_stack_depth > 0);

  /// This boolean value determines whether the library tracks the line number in the input.
  /// This value can be used for reporting errors to the user but can be disabled if it is
  /// not required.
  requires std::same_as<std::remove_cv_t<decltype(p.pos_tracking)>, bool>;

  /// The type used for floating point values or no_float_type. The latter indicates that floating point
  /// numbers should not be allowed in the input or passed to the backend.
  requires std::floating_point<typename Policies::float_type> || no_float<typename Policies::float_type>;

  /// The type used for integer values. The unsigned type will also be derived when necessary.
  requires std::signed_integral<typename Policies::integer_type>;

  /// Optional. The number of significant digits of a number retained by the number matcher. If present, it must be
  /// an unsigned integer.
  requires !requires { p.max_significant_digits; } || std::unsigned_integral<decltype(p.max_significant_digits)>;

  /// Optional. If true, JSON-C style comments are permitted wherever whitespace may appear. If present, it must be a
  /// bool.
  requires !requires { p.comments; } || std::same_as<std::remove_cv_t<decltype(p.comments)>, bool>;
};

namespace details {

/// \tparam Policies  A type which satisfies the policies concept.
/// \returns The value of Policies::comments if the policy provides it, otherwise false.
template <policies Policies> consteval bool comments_enabled() noexcept {
  if constexpr (requires { Policies::comments; }) {
    return Policies::comments;
  } else {
    return false;
  }
}

}  // end namespace details

/// \brief The concept backend<Backend> is satisfied by a type which can receive the events generated by the parser.
///
/// A backend type must provide:
/// - A member type `policies` which satisfies the policies concept.
/// - `result()`: called by parser<>::eof(), which returns its result. The result type is not constrained.
/// - The following member functions, each of which returns a value that is convertible to std::error_code. Returning
///   an error code stops the parse and the error is reported by the parser.
///   - `string_value(std::u8string_view)`: a string value has been parsed.
///   - `integer_value(policies::integer_type)`: an integer value has been parsed.
///   - `float_value(policies::float_type)`: a floating-point value has been parsed. Required only if
///     `policies::float_type` is not no_float_type.
///   - `boolean_value(bool)`: a boolean value has been parsed.
///   - `null_value()`: a null value has been parsed.
///   - `begin_array()`/`end_array()`: the start and end of an array.
///   - `element()` (optional): called before each array element.
///   - `begin_object()`/`end_object()`: the start and end of an object.
///   - `key(std::u8string_view)`: an object key has been parsed.
///
/// See peejay::null for a minimal example.
template <typename Backend>
concept backend = requires(Backend &&be) {
  /// There must be a member type "policies" which conforms to the "policies" concept.
  requires policies<typename std::remove_reference_t<Backend>::policies>;

  /// Returns the result of the parse. If the parse was successful, this
  /// function is called by parser<>::eof() which will return its result. The result type is defined by the backend
  /// object and not constrained here.
  be.result();

  /// Called when a JSON string has been parsed.
  { be.string_value(std::u8string_view{}) } -> std::convertible_to<std::error_code>;
  /// Called when an integer value has been parsed.
  {
    be.integer_value(std::make_signed_t<typename std::remove_reference_t<Backend>::policies::integer_type>{})
  } -> std::convertible_to<std::error_code>;
  requires requires {
    requires no_float<typename std::remove_reference_t<Backend>::policies::float_type> || requires {
      {
        /// Called when a floating-point value has been parsed.
        be.float_value(typename std::remove_reference_t<Backend>::policies::float_type{})
      } -> std::convertible_to<std::error_code>;
    };
  };
  /// Called when a boolean value has been parsed.
  { be.boolean_value(bool{}) } -> std::convertible_to<std::error_code>;
  /// Called when a null value has been parsed.
  { be.null_value() } -> std::convertible_to<std::error_code>;

  /// Called to notify the start of an array. Subsequent event notifications are
  /// for members of this array until a matching call to end_array().
  { be.begin_array() } -> std::convertible_to<std::error_code>;
  /// Optional. Called before each array element. If present, it must return a value which is convertible to
  /// std::error_code.
  requires !requires { be.element(); } || requires {
    { be.element() } -> std::convertible_to<std::error_code>;
  };
  /// Called to indicate that an array has been completely parsed. This will always
  /// follow an earlier call to begin_array().
  { be.end_array() } -> std::convertible_to<std::error_code>;

  /// Called to notify the start of an object. Subsequent event notifications
  /// are for members of this object until a matching call to end_object().
  { be.begin_object() } -> std::convertible_to<std::error_code>;
  /// Called when an object key string has been parsed.
  { be.key(std::u8string_view{}) } -> std::convertible_to<std::error_code>;
  /// Called to indicate that an object has been completely parsed. This will
  /// always follow an earlier call to begin_object().
  { be.end_object() } -> std::convertible_to<std::error_code>;
};

}  // end namespace peejay

#endif  // PEEJAY_CONCEPTS_HPP
