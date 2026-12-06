//===- include/peejay/rules/errors.hpp --------------------*- mode: C++ -*-===//
//*                                *
//*   ___ _ __ _ __ ___  _ __ ___  *
//*  / _ \ '__| '__/ _ \| '__/ __| *
//* |  __/ |  | | | (_) | |  \__ \ *
//*  \___|_|  |_|  \___/|_|  |___/ *
//*                                *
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
/// \file errors.hpp
/// \brief Declares the errors that can be issued by the rules sub-library.
///
/// These are returned by the members of the peejay::rules namespace and are reported by the
/// parser in the same way as any other error returned by a backend.
#ifndef PEEJAY_RULES_ERRORS_HPP
#define PEEJAY_RULES_ERRORS_HPP

#include <string>
#include <system_error>
#include <type_traits>

#include "peejay/details/portab.hpp"

namespace peejay::rules {

/// The errors that can be issued by the rules sub-library.
enum class error : int {
  none,                   ///< No error.
  unexpected_null,        ///< A null value was encountered by a rule which does not accept one.
  unexpected_boolean,     ///< A boolean value was encountered by a rule which does not accept one.
  unexpected_number,      ///< A number was encountered by a rule which does not accept one.
  unexpected_string,      ///< A string was encountered by a rule which does not accept one.
  unexpected_array,       ///< An array was encountered by a rule which does not accept one.
  unexpected_end_array,   ///< The end of an array was encountered by a rule which was not parsing an array.
  unexpected_object,      ///< An object was encountered by a rule which does not accept one.
  unexpected_object_key,  ///< An object key was encountered by a rule which was not parsing an object.
  unexpected_end_object,  ///< The end of an object was encountered by a rule which was not parsing an object.

  unrecognized_property,    ///< An object key did not match any of the properties expected by the rule.
  incomplete_object,        ///< An object ended before all of its required properties had been seen.
  too_many_array_elements,  ///< An array contained more elements than the rule's maximum.
  unrecognized_enumerator,  ///< A string did not match any of the enumerators expected by the rule.
  no_active_rule,           ///< An event was received after the context's parse had ended.
};

// ******************
// * error category *
// ******************
/// The error category for peejay::rules::error values.
class error_category final : public std::error_category {
public:
  /// Returns a pointer to a C string naming the error category.
  ///
  /// \returns The string "peejay rule".
  [[nodiscard]] constexpr char const* name() const noexcept override { return "peejay rule"; }

  /// Returns a string describing the given error in the rules category.
  ///
  /// \param err  An error number which should be one of the values in the
  ///   peejay::rules::error enumeration.
  /// \returns  The message that corresponds to the error \p err. If PEEJAY_MINIMAL_ERROR_MESSAGES is non-zero, the
  ///   decimal value of \p err.
  [[nodiscard]] std::string message(int const err) const override {
#if PEEJAY_MINIMAL_ERROR_MESSAGES
    return std::to_string(err);
#else
    switch (static_cast<error>(err)) {
    case error::none: return "none";
    case error::unexpected_null: return "unexpected null";
    case error::unexpected_boolean: return "unexpected boolean";
    case error::unexpected_number: return "unexpected number";
    case error::unexpected_string: return "unexpected string";
    case error::unexpected_array: return "unexpected array";
    case error::unexpected_end_array: return "unexpected end of array";
    case error::unexpected_object: return "unexpected object";
    case error::unexpected_object_key: return "unexpected object key";
    case error::unexpected_end_object: return "unexpected end object";
    case error::unrecognized_property: return "unrecognized property";
    case error::incomplete_object: return "incomplete object";
    case error::too_many_array_elements: return "too many array elements";
    case error::unrecognized_enumerator: return "unrecognized enumerator";
    case error::no_active_rule: return "no active rule";
    default: break;
    }
    return "unknown PJ rule error code";
#endif  // PEEJAY_MINIMAL_ERROR_MESSAGES
  }
};

namespace details {

/// The single instance of the rules error category. It is constant-initialized, so using it needs no guard
/// variable, and (where supported) it is never destroyed, so it needs no exit-time destructor either.
#if defined(__has_cpp_attribute) && __has_cpp_attribute(clang::no_destroy)
[[clang::no_destroy]]
#endif
inline constinit error_category const error_category_instance;

}  // end namespace details

// make error code
// ~~~~~~~~~~~~~~~
/// Converts a peejay::rules::error value to a std::error_code.
///
/// \param e  The error value to be converted.
/// \returns  A std::error_code which encapsulates the error \p e.
[[nodiscard]] inline std::error_code make_error_code(error const e) noexcept {
  static_assert(std::is_same_v<std::underlying_type_t<error>, int>,
                "The underlying type of peejay::rules::error must be int");
  return {static_cast<int>(e), details::error_category_instance};
}

}  // end namespace peejay::rules

/// Allows peejay::rules::error values to be implicitly converted to std::error_code.
template <> struct std::is_error_code_enum<peejay::rules::error> : std::true_type {};

#endif  // PEEJAY_RULES_ERRORS_HPP
