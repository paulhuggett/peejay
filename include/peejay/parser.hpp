//===- include/peejay/parser.hpp --------------------------*- mode: C++ -*-===//
//*                                  *
//*  _ __   __ _ _ __ ___  ___ _ __  *
//* | '_ \ / _` | '__/ __|/ _ \ '__| *
//* | |_) | (_| | |  \__ \  __/ |    *
//* | .__/ \__,_|_|  |___/\___|_|    *
//* |_|                              *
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
/// \file parser.hpp
/// \brief Provides peejay::parser, the PJ JSON parser.
#ifndef PEEJAY_DETAILS_PARSER_HPP
#define PEEJAY_DETAILS_PARSER_HPP

#include <array>
#include <cassert>
#include <cmath>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <ostream>
#include <ranges>
#include <stack>
#include <string>
#include <system_error>
#include <type_traits>
#include <utility>
#include <variant>
#include <version>

#if defined(__cpp_lib_format) && __cpp_lib_format >= 201907L
#include <format>
#endif

// icubaby
#include "icubaby/icubaby.hpp"

// peejay local includes
#include "peejay/concepts.hpp"
#include "peejay/details/arrayvec.hpp"
#include "peejay/details/states.hpp"
#include "peejay/details/variant.hpp"
#include "peejay/error.hpp"

namespace peejay {

namespace details {

/// The keywords recognized by token_matcher.
enum class token : std::uint8_t { false_token, true_token, null_token };

template <backend Backend> class array_matcher;
template <backend Backend> class eof_matcher;
template <backend Backend> class number_matcher;
template <backend Backend> class object_matcher;
template <backend Backend> class root_matcher;
template <backend Backend> class string_matcher;
template <backend Backend> class token_matcher;
template <backend Backend> class whitespace_matcher;

/// Maps a parse-state group to the type of the matcher which handles it.
///
/// \tparam Group  The state group.
/// \tparam Backend  The parser backend type.
template <group Group, backend Backend> struct group_to_matcher {};
/// Maps group::array to array_matcher.
template <backend Backend> struct group_to_matcher<group::array, Backend> {
  /// The matcher type.
  using type = array_matcher<Backend>;
};
/// Maps group::eof to eof_matcher.
template <backend Backend> struct group_to_matcher<group::eof, Backend> {
  /// The matcher type.
  using type = eof_matcher<Backend>;
};
/// Maps group::number to number_matcher.
template <backend Backend> struct group_to_matcher<group::number, Backend> {
  /// The matcher type.
  using type = number_matcher<Backend>;
};
/// Maps group::object to object_matcher.
template <backend Backend> struct group_to_matcher<group::object, Backend> {
  /// The matcher type.
  using type = object_matcher<Backend>;
};
/// Maps group::root to root_matcher.
template <backend Backend> struct group_to_matcher<group::root, Backend> {
  /// The matcher type.
  using type = root_matcher<Backend>;
};
/// Maps group::string to string_matcher.
template <backend Backend> struct group_to_matcher<group::string, Backend> {
  /// The matcher type.
  using type = string_matcher<Backend>;
};
/// Maps group::token to token_matcher.
template <backend Backend> struct group_to_matcher<group::token, Backend> {
  /// The matcher type.
  using type = token_matcher<Backend>;
};
/// Maps group::whitespace to whitespace_matcher.
template <backend Backend> struct group_to_matcher<group::whitespace, Backend> {
  /// The matcher type.
  using type = whitespace_matcher<Backend>;
};
/// A helper type for convenient use of group_to_matcher<Group, Backend>::type.
template <group Group, backend Backend> using group_to_matcher_t = group_to_matcher<Group, Backend>::type;

/// True if \p Args is a single type which is the same as \p T.
/// \tparam T  The type to compare with.
/// \tparam Args  The types to be examined.
template <typename T, typename... Args> inline constexpr bool is_single_v = false;
/// The specialization for a single type, which is true if it is the same as T.
template <typename T, typename Arg> inline constexpr bool is_single_v<T, Arg> = std::is_same_v<T, Arg>;

}  // end namespace details


/// \brief A position within the input text.
///
/// This primary template is used when position tracking is disabled (see policies::pos_tracking) and has no members.
///
/// \tparam Enabled  True if position tracking is enabled.
template <bool Enabled> struct coord {};
/// \brief A position within the input text: used when position tracking is enabled.
template <> struct coord<true> {
  /// Compares two coordinates.
  friend constexpr std::strong_ordering operator<=>(coord const &, coord const &) noexcept = default;

#if defined(__cpp_lib_format) && __cpp_lib_format >= 201907L
  /// Writes a coordinate to an output stream in the form "(line)".
  /// \param c  The coordinate to be written.
  /// \param os  The output stream.
  /// \returns \p os.
  friend std::ostream &operator<<(std::ostream &os, coord<true> const &c) { return os << c.to_string(); }
  /// \returns The coordinate as a string in the form "(line)".
  [[nodiscard]] std::string to_string() const { return std::format("({})", line); }
#else
  /// Writes a coordinate to an output stream in the form "(line)".
  /// \param c  The coordinate to be written.
  /// \param os  The output stream.
  /// \returns \p os.
  friend std::ostream &operator<<(std::ostream &os, coord<true> const &c) {
    return os << '(' << c.line << ')';
  }
#endif
  /// The line number.
  unsigned line = 1U;
};

/// \brief The default parser policies. These satisfy the peejay::policies concept.
struct default_policies {
  /// The maximum length of strings that will be permitted before
  /// a string_too_long is raised.
  static constexpr std::size_t max_length = 64;
  /// The maximum nesting depth of values in the input. The top-level value is at depth 1 and a value inside an
  /// array or object is one deeper than its container. Exceeding this depth raises error::nesting_too_deep.
  static constexpr std::size_t max_stack_depth = 8;
  /// Should the library track the position (that is, the line number in the
  /// input). This can be important for detailed error reporting but can
  /// be unnecessary in some applications.
  static constexpr bool pos_tracking = true;
  /// Should JSON-C style comments (`//` line comments and C-style block comments) be accepted wherever whitespace is
  /// permitted? Comments are not part of standard JSON so this is disabled by default. When it is false, the code
  /// that recognizes comments is not compiled.
  static constexpr bool comments = false;

  /// Representation of floating-point numbers. Set to peejay::no_float_type
  /// to disable support altogether
  using float_type = double;
  /// Representation of integers. Select a suitable signed type for the
  /// expected input and target hardware.
  using integer_type = int;
};

//*                              *
//*  _ __  __ _ _ _ ___ ___ _ _  *
//* | '_ \/ _` | '_(_-</ -_) '_| *
//* | .__/\__,_|_| /__/\___|_|   *
//* |_|                          *
/// \brief The PJ JSON parser.
///
/// The parser is a push parser: input is supplied (in as many chunks as necessary) by calls to input(). As the
/// input is consumed, the parser calls the member functions of the backend object. Once all of the input has been
/// supplied, eof() completes the parse and returns the backend's result.
///
/// \tparam Backend   A type meeting the backend<> requirements. The backend
///                   instance's member functions are invoked as the parser
///                   encounters the contents of the input file.
template <backend Backend> class parser {
public:
  /// The parser policies, taken from the backend type.
  using policies = std::remove_reference_t<Backend>::policies;

  /// Constructs a parser with a default-constructed backend.
  constexpr parser() : parser(Backend{}) {}
  /// Copy constructor. The new parser has a copy of \p other's backend and continues from the same point in the
  /// input. Available only if the backend is held by value and is copy-constructible.
  /// \param other  The parser to be copied.
  constexpr parser(parser const& other) requires(!std::is_reference_v<Backend>) = default;
  /// Move constructor. This can throw only if moving the backend can throw, in which case \p other's parse state is
  /// unchanged.
  /// \param other  The parser to be moved.
  constexpr parser(parser &&other) = default;
  /// Constructs a parser with a copy of the given backend.
  /// \param backend  The backend to be copied.
  explicit parser(std::remove_reference_t<Backend> &backend) : backend_{backend} { this->init_stack(); }
  /// Constructs a parser from the given backend.
  /// \param backend  The backend to be moved into the parser.
  explicit parser(std::remove_reference_t<Backend> &&backend) : backend_{std::move(backend)} { this->init_stack(); }
  /// Constructs a parser whose backend is constructed from the given arguments. Available only if the backend is held
  /// by value.
  ///
  /// This constructor does not accept a single argument which is a parser or a non-const backend: those select the
  /// copy, move, or backend constructors instead.
  ///
  /// \tparam Args  The types of the arguments forwarded to the backend's constructor.
  /// \param args  Arguments forwarded to the backend's constructor.
  template <typename... Args>
    requires(!std::is_reference_v<Backend> && sizeof...(Args) > 0 &&
             !details::is_single_v<parser, std::remove_cvref_t<Args>...> && !details::is_single_v<Backend&, Args...> &&
             !details::is_single_v<Backend, Args...> && std::constructible_from<Backend, Args...>)
  explicit parser(Args&&... args) : backend_(std::forward<Args>(args)...) {
    this->init_stack();
  }
  /// Destructor.
  ~parser() noexcept {
    // Pop any states that may remain on the stack.
    while (!stack_.empty()) {
      this->pop();
    }
  }

  /// Copy assignment. This parser receives a copy of \p other's backend and continues from the same point in the
  /// input. Available only if the backend is held by value and is copy-assignable. If copying the backend throws,
  /// this parser is unchanged.
  /// \param other  The parser to be copied.
  /// \returns *this.
  parser &operator=(parser const &other) = default;
  /// Move assignment. This can throw only if moving the backend can throw, in which case the parse state of both
  /// parsers is unchanged.
  /// \param other  The parser to be moved.
  /// \returns *this.
  parser &operator=(parser &&other) = default;

  /// Parses a chunk of JSON input. This function may be called repeatedly with
  /// portions of the source data (for example, as the data is received from an
  /// external source). Once all the data has been received, call the
  /// parser::eof() method. If the parser is in an error state, the input is
  /// ignored.
  ///
  /// \tparam Range An input range that yields char8_t.
  /// \param range  The range of UTF-8 code units to be processed.
  /// \returns *this
  template <std::ranges::input_range Range>
    requires(std::is_same_v<std::ranges::range_value_t<Range>, char8_t>)
  parser& input(Range const& range) {
    if (error_) {
      return *this;
    }
    for (char8_t const cu : range) {
      this->consume_code_unit(cu);
      if (error_) {
        break;
      }
    }
    return *this;
  }

  /// Parses a chunk of input in any of the encodings that icubaby can convert to UTF-8. Each code unit in \p range is
  /// passed to \p transcoder and the UTF-8 that it produces is parsed as if by input(Range const&). Like that
  /// overload, this function may be called repeatedly: pass the same transcoder to each call so that a multi-byte
  /// sequence may be split between chunks. If the parser is in an error state, the input is ignored.
  ///
  /// An ill-formed sequence in \p range causes \p transcoder's well_formed() member to become false. If
  /// \p stop_on_ill_formed is true, the parser then records error::ill_formed_input and the rest of \p range is
  /// ignored; the output produced by the code unit that revealed the error is discarded. If \p stop_on_ill_formed is
  /// false, the transcoder replaces each ill-formed sequence with U+FFFD REPLACEMENT CHARACTER and parsing continues.
  ///
  /// The transcoder's well_formed() remains false once it has seen ill-formed input, so a later call with
  /// \p stop_on_ill_formed set to true stops at its first code unit. Once all the input has been supplied, call
  /// eof(Transcoder&, bool) to detect a sequence left incomplete at the end of the input.
  ///
  /// \tparam Transcoder  An icubaby transcoder type whose output type is char8_t.
  /// \tparam Range  An input range that yields the transcoder's input type.
  /// \param transcoder  The transcoder that converts the code units of \p range to UTF-8.
  /// \param range  The range of code units, in the transcoder's source encoding, to be processed.
  /// \param stop_on_ill_formed  If true, an ill-formed sequence in \p range stops the parse with an error. If false,
  ///   it is replaced by U+FFFD and parsing continues.
  /// \returns *this
  template <typename Transcoder, std::ranges::input_range Range>
    requires(icubaby::is_transcoder<Transcoder> && std::is_same_v<typename Transcoder::output_type, char8_t> &&
             std::is_same_v<std::ranges::range_value_t<Range>, typename Transcoder::input_type>)
  parser& input(Transcoder& transcoder, Range const& range, bool const stop_on_ill_formed = false) {
    if (error_) {
      return *this;
    }
    using input_type = Transcoder::input_type;
    std::array<char8_t, icubaby::max_output_bytes<input_type, char8_t>> buffer{};
    for (input_type const cu : range) {
      auto const* const end = transcoder(cu, buffer.data());
      if (stop_on_ill_formed && !transcoder.well_formed()) {
        this->set_error_and_pop(error::ill_formed_input);
        break;
      }
      for (auto const* it = buffer.data(); it != end && !error_; ++it) {
        this->consume_code_unit(*it);
      }
      if (error_) {
        break;
      }
    }
    return *this;
  }

  /// Informs the parser that the complete input stream has been passed by calls
  /// to parser<>::input(). Brings the parser to the completed state to ensure that
  /// complete objects have been consumed. The parse stack is then reinitialized so
  /// that further calls to input() begin a new document. The error, the input
  /// position, and the backend are not reset: use reset() to do that.
  ///
  /// \returns The result of calling the backend object's result() member.
  decltype(auto) eof();

  /// Informs the parser that the complete input stream has been passed by calls to input(Transcoder&, Range const&,
  /// bool). This calls \p transcoder's end_cp() to detect a sequence left incomplete at the end of the input and then
  /// behaves as eof().
  ///
  /// If the input ended part-way through a sequence, the transcoder's well_formed() member becomes false. If
  /// \p stop_on_ill_formed is true, the parser then records error::ill_formed_input. If \p stop_on_ill_formed is
  /// false, the U+FFFD REPLACEMENT CHARACTER that the transcoder produces is parsed.
  ///
  /// As with input(Transcoder&, Range const&, bool), well_formed() remains false once the transcoder has seen
  /// ill-formed input, so if \p stop_on_ill_formed is true and the transcoder has seen ill-formed input at any point,
  /// the error is recorded. end_cp() is called even if the parser is already in an error state, so that the
  /// transcoder is always ready for another document.
  ///
  /// \tparam Transcoder  An icubaby transcoder type whose output type is char8_t.
  /// \param transcoder  The transcoder that was passed to input().
  /// \param stop_on_ill_formed  If true, an incomplete sequence at the end of the input stops the parse with an
  ///   error. If false, it is replaced by U+FFFD and parsing continues.
  /// \returns The result of calling the backend object's result() member.
  template <typename Transcoder>
    requires(icubaby::is_transcoder<Transcoder> && std::is_same_v<typename Transcoder::output_type, char8_t>)
  decltype(auto) eof(Transcoder& transcoder, bool const stop_on_ill_formed = false) {
    std::array<char8_t, icubaby::max_output_bytes<typename Transcoder::input_type, char8_t>> buffer{};
    auto const* const end = transcoder.end_cp(buffer.data());
    if (!error_) {
      if (stop_on_ill_formed && !transcoder.well_formed()) {
        this->set_error_and_pop(error::ill_formed_input);
      } else {
        for (auto const* it = buffer.data(); it != end && !error_; ++it) {
          this->consume_code_unit(*it);
        }
      }
    }
    return this->eof();
  }

  ///@{
  /// Restores the parser to the state of a newly constructed one: any partial parse is discarded, the error is
  /// cleared, the input position returns to the start, and the backend is replaced by a new one constructed from
  /// \p args. The new backend is constructed before anything else is changed, so if its constructor throws, the
  /// parser is unchanged.
  ///
  /// Available only if the backend is held by value. A single argument which is a backend selects the
  /// reset(Backend const&) or reset(Backend&&) overload instead.
  ///
  /// \tparam Args  The types of the arguments forwarded to the backend's constructor.
  /// \param args  Arguments forwarded to the backend's constructor.
  /// \returns *this.
  template <typename... Args>
    requires(!std::is_reference_v<Backend> && !details::is_single_v<Backend, std::remove_cvref_t<Args>...> &&
             std::constructible_from<Backend, Args...> && std::is_move_assignable_v<Backend>)
  parser& reset(Args&&... args) {
    backend_ = Backend(std::forward<Args>(args)...);
    this->reset_state();
    return *this;
  }
  /// Restores the parser to the state of a newly constructed one, as reset(Args&&...), with a copy of \p backend as
  /// its backend. The backend is assigned before anything else is changed, so if the assignment throws, the rest of
  /// the parser is unchanged.
  ///
  /// Available only if the backend is held by value and is copy-assignable.
  ///
  /// \param backend  The backend to be copied.
  /// \returns *this.
  parser& reset(std::remove_reference_t<Backend> const& backend)
    requires(!std::is_reference_v<Backend> && std::is_copy_assignable_v<Backend>)
  {
    backend_ = backend;
    this->reset_state();
    return *this;
  }
  /// Restores the parser to the state of a newly constructed one, as reset(Args&&...), with \p backend moved into
  /// it as its backend. The backend is assigned before anything else is changed, so if the assignment throws, the
  /// rest of the parser is unchanged.
  ///
  /// Available only if the backend is held by value and is move-assignable.
  ///
  /// \param backend  The backend to be moved into the parser.
  /// \returns *this.
  parser& reset(std::remove_reference_t<Backend>&& backend)
    requires(!std::is_reference_v<Backend> && std::is_move_assignable_v<Backend>)
  {
    backend_ = std::move(backend);
    this->reset_state();
    return *this;
  }
  /// Restores the parser to the state of a newly constructed one: any partial parse is discarded, the error is
  /// cleared, and the input position returns to the start. The parser continues to refer to the same backend, which
  /// is not changed.
  ///
  /// Available only if the parser refers to its backend.
  ///
  /// \returns *this.
  parser& reset()
    requires(std::is_reference_v<Backend>)
  {
    this->reset_state();
    return *this;
  }
  ///@}

  ///@{

  /// \returns True if the parser has signalled an error.
  [[nodiscard]] constexpr bool has_error() const noexcept { return bool{error_}; }
  /// \returns The error code held by the parser.
  [[nodiscard]] constexpr std::error_code const &last_error() const noexcept { return error_; }
  ///@}

  ///@{
  /// \returns The backend object.
  [[nodiscard]] constexpr Backend &backend() & noexcept { return backend_; }
  /// \returns The backend object.
  [[nodiscard]] constexpr Backend const &backend() const & noexcept { return backend_; }
  /// \returns The backend object, moved from the parser.
  [[nodiscard]] constexpr Backend &&backend() && noexcept { return std::move(backend_); }
  ///@}

  ///@{
  /// Returns the parser's position in the input text. If input position tracking is disabled,
  /// via policies::pos_tracking, the returned object has no members.
  /// \returns The current position in the input text.
  [[nodiscard]] constexpr coord<policies::pos_tracking> input_pos() const noexcept { return pos_; }
  /// Returns the position of the most recent token in the input text. If input position tracking is disabled,
  /// via policies::pos_tracking, the returned object has no members.
  /// \returns The position of the most recent token.
  [[nodiscard]] constexpr coord<policies::pos_tracking> pos() const noexcept { return matcher_pos_; }
  ///@}

private:
  using array_matcher = details::array_matcher<Backend>;
  using eof_matcher = details::eof_matcher<Backend>;
  using number_matcher = details::number_matcher<Backend>;
  using root_matcher = details::root_matcher<Backend>;
  using string_matcher = details::string_matcher<Backend>;
  using object_matcher = details::object_matcher<Backend>;
  using token_matcher = details::token_matcher<Backend>;
  using whitespace_matcher = details::whitespace_matcher<Backend>;

  friend array_matcher;
  friend eof_matcher;
  friend number_matcher;
  friend object_matcher;
  friend root_matcher;
  friend string_matcher;
  friend token_matcher;
  friend whitespace_matcher;

  /// Records an error for this parse. The parse will stop as soon as a non-zero
  /// error code is recorded. An error may be reported at any time during the
  /// parse; all subsequent text is ignored.
  ///
  /// An existing error cannot be cleared: if the parser is already in an error
  /// state, \p err must also represent an error.
  ///
  /// \param err  The json error code to be stored in the parser.
  /// \returns True if \p err represented an error condition, false otherwise.
  bool set_error(std::error_code const &err) noexcept {
    assert(!error_ || err);
    error_ = err;
    return this->has_error();
  }
  /// Records an error from peejay's own error enumeration and, if it is an error, pops the top-most matcher. Kept
  /// out of line so that each of the many call sites is no more than a call.
  ///
  /// \param err  The peejay error to be stored in the parser.
  /// \returns True if \p err represented an error condition, false otherwise.
  PEEJAY_NOINLINE bool set_error_and_pop(error const err) noexcept {
    return this->set_error_and_pop(std::error_code{err});
  }
  /// Records an error for this parse (see set_error()) and, if \p err represents
  /// an error, pops the top-most matcher from the parse stack.
  ///
  /// \param err  The json error code to be stored in the parser.
  /// \returns True if \p err represented an error condition, false otherwise.
  bool set_error_and_pop(std::error_code const &err) noexcept {
    bool const res = this->set_error(err);
    if (res) {
      this->pop();
    }
    return res;
  }
  /// Increments the row number.
  void advance_row() noexcept {
    if constexpr (policies::pos_tracking) {
      ++pos_.line;
    }
  }

  /// \name Managing the parse stack
  ///@{

  /// Pushes a new state onto the parse stack. If doing so would exceed policies::max_stack_depth (the whitespace
  /// matcher may use one extra entry reserved for it), error::nesting_too_deep is recorded and the current top of
  /// stack is popped.
  ///
  /// \param next_state  The state to be pushed.
  /// \returns True if the state was pushed, false if the stack was full.
  bool push(details::state next_state);
  /// Pushes a new state onto the parse stack and constructs the matcher which handles it
  /// (one which carries additional state) in the parser's matcher storage.
  ///
  /// \tparam NextState  The state to be pushed.
  /// \tparam Args  The types of the arguments forwarded to the matcher's constructor.
  /// \param args  Arguments forwarded to the matcher's constructor.
  template <details::state NextState, typename... Args> void push_terminal(Args &&...args);

  /// \returns The state on top of the parse stack.
  /// \pre  The stack must contain at least one element.
  [[nodiscard]] constexpr details::state get_state() const noexcept {
    assert(!stack_.empty());
    return stack_.top();
  }

  /// Replaces the state on top of the parse stack.
  /// \pre  The stack must contain at least one element.
  /// \param state  The new state. This must belong to the same group as the state that it replaces.
  void set_state(details::state const state) noexcept {
    assert(!stack_.empty());
    assert(get_group(stack_.top()) == get_group(state));
    stack_.top() = state;
  }
  /// Remove the top-most match from the parse stack.
  /// \pre  The stack must contain at least one element
  void pop() noexcept;

  /// Pushes a matcher for a number.
  void push_number_matcher() { this->push_terminal<details::state::number_start>(); }
  /// Pushes a matcher for a string.
  /// \param object_key  True if the string is an object key, false if it is a value.
  void push_string_matcher(bool const object_key) { this->push_terminal<details::state::string_start>(object_key); }
  /// Pushes a matcher for one of the keywords "true", "false", or "null".
  /// \param t  The keyword to be matched.
  void push_token_matcher(details::token const t) { this->push_terminal<details::state::token_start>(t); }

  /// Pushes a matcher for any JSON value.
  void push_root_matcher() { this->push(details::state::root_start); }
  /// Pushes a matcher for whitespace.
  void push_whitespace_matcher() { this->push(details::state::whitespace_start); }
  /// Pushes a matcher for an array.
  void push_array_matcher() { this->push(details::state::array_start); }
  /// Pushes a matcher for an object.
  void push_object_matcher() { this->push(details::state::object_start); }
  /// Pushes a matcher for the end of the input.
  void push_eof_matcher() { this->push(details::state::eof_start); }
  ///@}

  /// Passes a single code unit to the matcher(s) on the parse stack until it is consumed or an error is raised.
  /// \param code_unit  The UTF-8 code unit to be consumed.
  void consume_code_unit(char8_t code_unit);
  /// Signals the end of the input to the matchers on the parse stack until the stack is empty or an error is
  /// raised.
  void consume_eof();

  /// The number of entries at the bottom of the parse stack which never count towards policies::max_stack_depth:
  /// the matcher for the end of the input.
  static constexpr auto initial_stack_size = std::size_t{1};
  /// An extra stack entry reserved for the whitespace matcher. Whitespace may be pushed on top of the matcher for
  /// the most deeply nested value (or the root matcher which is about to be replaced by it). The whitespace matcher
  /// never pushes another matcher so a single entry is always sufficient and whitespace never counts towards
  /// policies::max_stack_depth.
  static constexpr auto whitespace_stack_size = std::size_t{1};

  /// Returns everything except the backend to the state of a newly constructed parser.
  void reset_state() {
    while (!stack_.empty()) {
      this->pop();
    }
    error_ = std::error_code{};
    pos_ = coord<policies::pos_tracking>{};
    matcher_pos_ = coord<policies::pos_tracking>{};
    this->init_stack();
  }

  /// Initializes the parse stack ready to match a single top-level value.
  void init_stack() {
    // The EOF matcher is placed at the bottom of the stack to ensure that the
    // input JSON ends after a single top-level object.
    this->push_eof_matcher();
    // Match a top-level object.
    this->push_root_matcher();
    // +1 here accounts for the root matcher. This removes itself from the stack
    // before pushing the matcher for the object type it has identified. It therefore
    // doesn't count towards the maximum stack depth.
    assert(stack_.size() == initial_stack_size + 1);
  }

  /// The backend object which receives notifications from the parser.
  ///
  /// The defaulted copy and move assignment operators assign members in declaration order, and the
  /// backend is the only member whose assignment might throw. Assigning it first means that the
  /// parser is left unchanged if it does.
  [[no_unique_address]] Backend backend_;
  /// The parse stack.
  std::stack<details::state,
             arrayvec<details::state, policies::max_stack_depth + initial_stack_size + whitespace_stack_size>>
      stack_;
  /// Storage for the active matcher which carries state of its own (if any).
  details::variant<type_list::type_list<string_matcher, number_matcher, token_matcher>> storage_;
  /// The error (if any) raised by the parse.
  std::error_code error_;

  /// The row number of the parse within the input stream.
  [[no_unique_address]] coord<policies::pos_tracking> pos_;
  /// The row number of the most recent token consumed from the input.
  [[no_unique_address]] coord<policies::pos_tracking> matcher_pos_;
};

/// Deduction guide for copying or moving a parser.
template <backend Backend> explicit parser(parser<Backend>) -> parser<Backend>;
/// Deduction guide for constructing a parser from a backend.
template <backend Backend> explicit parser(Backend &&) -> parser<Backend>;

/// Creates a parser for the given backend.
///
/// \tparam Backend  A type meeting the backend<> requirements.
/// \param backend  The backend object which will receive notifications from the parser. It is forwarded to the
///   parser's constructor.
/// \returns A new parser instance.
template <backend Backend> decltype(auto) make_parser(Backend &&backend) {
  return parser<Backend>(std::forward<Backend>(backend));
}

}  // end namespace peejay

#include "peejay/details/parser_impl.hpp"
#include "peejay/matchers/array.hpp"
#include "peejay/matchers/eof.hpp"
#include "peejay/matchers/number.hpp"
#include "peejay/matchers/object.hpp"
#include "peejay/matchers/root.hpp"
#include "peejay/matchers/string.hpp"
#include "peejay/matchers/token.hpp"
#include "peejay/matchers/whitespace.hpp"

#endif  // PEEJAY_DETAILS_PARSER_HPP
