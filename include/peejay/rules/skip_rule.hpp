//===- include/peejay/rules/skip_rule.hpp -----------------*- mode: C++ -*-===//
//*      _    _                    _       *
//*  ___| | _(_)_ __    _ __ _   _| | ___  *
//* / __| |/ / | '_ \  | '__| | | | |/ _ \ *
//* \__ \   <| | |_) | | |  | |_| | |  __/ *
//* |___/_|\_\_| .__/  |_|   \__,_|_|\___| *
//*            |_|                         *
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
/// \file skip_rule.hpp
/// \brief Provides a rule which accepts any JSON value and discards it.
#ifndef PEEJAY_RULES_SKIP_RULE_HPP
#define PEEJAY_RULES_SKIP_RULE_HPP

#include "peejay/rules/rule.hpp"

// Standard library
#include <cassert>
#include <cstddef>

namespace peejay::rules {

/// The value_type of skip_rule. It holds nothing because skip_rule does not store the value that it skips.
struct skipped_value {};

/// \brief A rule which accepts any JSON value and discards it.
///
/// An array or object is skipped along with all of its contents, however deeply they are nested. The rule pops itself
/// once the whole value has been consumed. It pushes no other rules, so it needs only a single stack frame.
///
/// A typical use is in an override of object_rule::unknown_key() to ignore the values of keys which are not
/// recognized. It can also be one of an object_rule's UserRules, so that a property whose value is a skipped_value is
/// accepted and ignored, or the root of a context, which then accepts any JSON.
///
/// \tparam Policies  The parser policies.
template <policies Policies = default_policies> class skip_rule final : public rule<Policies> {
public:
  /// The parser policies.
  using policies = Policies;
  /// The type of the value "stored" by this rule.
  using value_type = skipped_value;

  /// Constructs a rule which will skip the next value.
  constexpr skip_rule() noexcept = default;
  /// \param value  Ignored. This constructor allows the rule to be one of an object_rule's UserRules.
  explicit constexpr skip_rule(value_type* const value) noexcept { (void)value; }

  /// \returns The name of this rule.
  [[nodiscard]] constexpr char const* name() const noexcept override { return "skip"; }

  /// Discards an integer value. Pops this rule if the value is not inside an array or object.
  /// \param context  The parse context.
  /// \param value  The integer value (ignored).
  /// \returns Success.
  std::error_code integer_value(context_base<Policies>* const context,
                                Policies::integer_type const value) noexcept override {
    (void)value;
    return this->end_value(context);
  }
  /// Discards a floating-point value. Pops this rule if the value is not inside an array or object.
  /// \param context  The parse context.
  /// \param value  The floating-point value (ignored).
  /// \returns Success.
  std::error_code float_value(context_base<Policies>* const context,
                              Policies::float_type const value) noexcept override {
    (void)value;
    return this->end_value(context);
  }
  /// Discards a string value. Pops this rule if the value is not inside an array or object.
  /// \param context  The parse context.
  /// \param value  The string value (ignored).
  /// \returns Success.
  std::error_code string_value(context_base<Policies>* const context,
                               std::u8string_view const value) noexcept override {
    (void)value;
    return this->end_value(context);
  }
  /// Discards a boolean value. Pops this rule if the value is not inside an array or object.
  /// \param context  The parse context.
  /// \param value  The boolean value (ignored).
  /// \returns Success.
  std::error_code boolean_value(context_base<Policies>* const context, bool const value) noexcept override {
    (void)value;
    return this->end_value(context);
  }
  /// Discards a null value. Pops this rule if the value is not inside an array or object.
  /// \param context  The parse context.
  /// \returns Success.
  std::error_code null_value(context_base<Policies>* const context) noexcept override {
    return this->end_value(context);
  }

  /// Called at the start of an array.
  /// \param context  The parse context.
  /// \returns Success.
  std::error_code begin_array(context_base<Policies>* const context) noexcept override {
    (void)context;
    ++depth_;
    return {};
  }
  /// Called at the end of an array. Pops this rule if the array is not inside another array or object.
  /// \param context  The parse context.
  /// \returns Success.
  std::error_code end_array(context_base<Policies>* const context) noexcept override {
    return this->end_container(context);
  }

  /// Called at the start of an object.
  /// \param context  The parse context.
  /// \returns Success.
  std::error_code begin_object(context_base<Policies>* const context) noexcept override {
    (void)context;
    ++depth_;
    return {};
  }
  /// Discards an object key.
  /// \param context  The parse context.
  /// \param k  The object key (ignored).
  /// \returns Success.
  std::error_code key(context_base<Policies>* const context, std::u8string_view const k) noexcept override {
    (void)context;
    (void)k;
    assert(depth_ > 0 && "a key must be inside an object");
    return {};
  }
  /// Called at the end of an object. Pops this rule if the object is not inside an array or another object.
  /// \param context  The parse context.
  /// \returns Success.
  std::error_code end_object(context_base<Policies>* const context) noexcept override {
    return this->end_container(context);
  }

private:
  /// Called when a value has been consumed. Pops this rule if the value was not inside an array or object.
  /// \param context  The parse context.
  /// \returns Success.
  std::error_code end_value(context_base<Policies>* const context) noexcept {
    return depth_ == 0 ? this->pop(context) : std::error_code{};
  }
  /// Called at the end of an array or object.
  /// \param context  The parse context.
  /// \returns Success.
  std::error_code end_container(context_base<Policies>* const context) noexcept {
    assert(depth_ > 0 && "the end of a container must match its start");
    --depth_;
    return this->end_value(context);
  }

  /// The number of arrays and objects which have been started but not yet ended. The parser limits nesting to
  /// Policies::max_stack_depth, so this cannot overflow.
  std::size_t depth_ = 0;
};

}  // end namespace peejay::rules

#endif  // PEEJAY_RULES_SKIP_RULE_HPP
