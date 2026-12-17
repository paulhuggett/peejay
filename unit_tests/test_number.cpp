//===- unit_tests/test_number.cpp -----------------------------------------===//
//*                        _                *
//*  _ __  _   _ _ __ ___ | |__   ___ _ __  *
//* | '_ \| | | | '_ ` _ \| '_ \ / _ \ '__| *
//* | | | | |_| | | | | | | |_) |  __/ |    *
//* |_| |_|\__,_|_| |_| |_|_.__/ \___|_|    *
//*                                         *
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
#include "peejay/json.hpp"
#include "peejay/null.hpp"

// Standard Library
#include <charconv>
#include <limits>
#include <stdexcept>
#include <string_view>

// Google test/mock/fuzz
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#if defined(PEEJAY_FUZZTEST) && PEEJAY_FUZZTEST
#include <fuzztest/fuzztest.h>
#endif

// Local
#include "callbacks.hpp"
#include "config.hpp"

using namespace std::string_literals;
using namespace std::string_view_literals;

using peejay::error;
using peejay::make_parser;
using peejay::parser;

using testing::DoubleEq;
using testing::InSequence;
using testing::IsNan;
using testing::StrictMock;

namespace {
class Number : public ::testing::Test {
protected:
  mockable_callbacks<peejay::default_policies> mock_;
};

// NOLINTNEXTLINE
TEST_F(Number, Zero) {
  EXPECT_CALL(mock_.callbacks, integer_value(0)).Times(1);
  parser p{mock_.proxy};
  p.input(u8"0"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Number, NegativeZero) {
  EXPECT_CALL(mock_.callbacks, integer_value(0)).Times(1);
  parser p{mock_.proxy};
  p.input(u8"-0"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Number, One) {
  EXPECT_CALL(mock_.callbacks, integer_value(1)).Times(1);
  parser p{mock_.proxy};
  p.input(u8" 1 "sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Number, Ten) {
  EXPECT_CALL(mock_.callbacks, integer_value(10)).Times(1);
  parser p{mock_.proxy};
  p.input(u8"10"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Number, LeadingZero) {
  EXPECT_CALL(mock_.callbacks, integer_value(0)).Times(1);
  parser p{mock_.proxy};
  p.input(u8"01"sv).eof();
  EXPECT_EQ(p.last_error(), make_error_code(error::unexpected_extra_input))
      << "Real error was: " << p.last_error().message();

  std::error_code const& err = p.last_error();
  EXPECT_GE(err.category().message(err.value()).length(), 0);
}

// NOLINTNEXTLINE
TEST_F(Number, MinusOne) {
  EXPECT_CALL(mock_.callbacks, integer_value(-1)).Times(1);
  parser p{mock_.proxy};
  p.input(u8"-1"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Number, LeadingPlusExtensionDisabled) {
  parser p{mock_.proxy};
  p.input(u8"+1"sv).eof();
  EXPECT_TRUE(p.has_error());
  EXPECT_EQ(p.last_error(), make_error_code(error::expected_token)) << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Number, MinusOneLeadingZero) {
  EXPECT_CALL(mock_.callbacks, integer_value(0)).Times(1);
  parser p{mock_.proxy};
  p.input(u8"-01"sv).eof();
  EXPECT_EQ(p.last_error(), make_error_code(error::unexpected_extra_input))
      << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Number, MinusOnly) {
  parser p{mock_.proxy};
  p.input(u8"-"sv).eof();
  EXPECT_EQ(p.last_error(), make_error_code(error::expected_digits)) << "Real error was: " << p.last_error().message();

  std::error_code const& err = p.last_error();
  EXPECT_GE(err.category().message(err.value()).length(), 0);
}
// NOLINTNEXTLINE
TEST_F(Number, MinusMinus) {
  parser p{mock_.proxy};
  p.input(u8"--"sv).eof();
  EXPECT_EQ(p.last_error(), make_error_code(error::expected_digits)) << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Number, AllDigits) {
  EXPECT_CALL(mock_.callbacks, integer_value(INT64_C(1234567890))).Times(1);
  parser p{mock_.proxy};
  p.input(u8"1234567890"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Number, PositivePi) {
  EXPECT_CALL(mock_.callbacks, float_value(DoubleEq(3.1415))).Times(1);
  parser p{mock_.proxy};
  p.input(u8"3.1415"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Number, NegativePi) {
  EXPECT_CALL(mock_.callbacks, float_value(DoubleEq(-3.1415))).Times(1);
  parser p{mock_.proxy};
  p.input(u8"-3.1415"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Number, PositiveZeroPoint45) {
  EXPECT_CALL(mock_.callbacks, float_value(DoubleEq(0.45))).Times(1);
  parser p{mock_.proxy};
  p.input(u8"0.45"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Number, NegativeZeroPoint45) {
  EXPECT_CALL(mock_.callbacks, float_value(DoubleEq(-0.45))).Times(1);
  parser p{mock_.proxy};
  p.input(u8"-0.45"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Number, ZeroExp2) {
  EXPECT_CALL(mock_.callbacks, float_value(0)).Times(1);
  parser p{mock_.proxy};
  p.input(u8"0e2"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Number, OneExp2) {
  EXPECT_CALL(mock_.callbacks, float_value(100)).Times(1);
  parser p{mock_.proxy};
  p.input(u8"1e2"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Number, OneExpPlus2) {
  EXPECT_CALL(mock_.callbacks, float_value(100)).Times(1);
  parser p{mock_.proxy};
  p.input(u8"1e+2"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Number, ZeroPointZeroOne) {
  EXPECT_CALL(mock_.callbacks, float_value(DoubleEq(0.01))).Times(1);
  parser p{mock_.proxy};
  p.input(u8"0.01"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Number, OneExpMinus2) {
  EXPECT_CALL(mock_.callbacks, float_value(DoubleEq(0.01))).Times(1);
  parser p{mock_.proxy};
  p.input(u8"1e-2"sv).eof();
  EXPECT_FALSE(p.has_error());
}

// NOLINTNEXTLINE
TEST_F(Number, OneCapitalExpMinus2) {
  EXPECT_CALL(mock_.callbacks, float_value(DoubleEq(0.01))).Times(1);
  parser p{mock_.proxy};
  p.input(u8"1E-2"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Number, OneExpMinusZero2) {
  EXPECT_CALL(mock_.callbacks, float_value(DoubleEq(0.01))).Times(1);
  parser p{mock_.proxy};
  p.input(u8"1E-02"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Number, IntegerMax) {
  constexpr auto long_max = std::numeric_limits<decltype(mock_.proxy)::policies::integer_type>::max();
  auto const str_max = to_u8string(long_max);

  EXPECT_CALL(mock_.callbacks, integer_value(long_max)).Times(1);
  parser p{mock_.proxy};
  input(p, str_max).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}

TEST_F(Number, IntegerOverflowToFloat) {
  EXPECT_CALL(mock_.callbacks, float_value(DoubleEq(2.1e19))).Times(1);
  parser p{mock_.proxy};
  p.input(u8"21000000000000000000"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Number, RealPositiveOverflow) {
  parser p{mock_.proxy};
  p.input(u8"123123e100000"sv).eof();
  EXPECT_EQ(p.last_error(), make_error_code(error::number_out_of_range))
      << "Real error was: " << p.last_error().message();

  std::error_code const& err = p.last_error();
  EXPECT_GE(err.category().message(err.value()).length(), 0);
}

// NOLINTNEXTLINE
TEST_F(Number, RealPositiveOverflow2) {
  parser p{mock_.proxy};
  p.input(u8"9999E999"sv).eof();
  EXPECT_EQ(p.last_error(), make_error_code(error::number_out_of_range))
      << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Number, RealUnderflow) {
  EXPECT_CALL(mock_.callbacks, float_value(DoubleEq(0))).Times(1);
  parser p = make_parser(mock_.proxy);
  p.input(u8"123e-10000000"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Number, BadExponentDigit) {
  parser p{mock_.proxy};
  p.input(u8"1Ex"sv).eof();
  EXPECT_EQ(p.last_error(), make_error_code(error::unrecognized_token))
      << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Number, BadFractionDigit) {
  parser p{mock_.proxy};
  p.input(u8"1.."sv).eof();
  EXPECT_EQ(p.last_error(), make_error_code(error::unrecognized_token))
      << "Real error was: " << p.last_error().message();
}
// NOLINTNEXTLINE
TEST_F(Number, BadExponentAfterPoint) {
  parser p{mock_.proxy};
  p.input(u8"1.E"sv).eof();
  EXPECT_EQ(p.last_error(), make_error_code(error::unrecognized_token))
      << "Real error was: " << p.last_error().message();
}
// NOLINTNEXTLINE
TEST_F(Number, LeadingDotExtensionDisabled) {
  auto p = make_parser(mock_.proxy);
  p.input(u8".1234"sv).eof();
  EXPECT_EQ(p.last_error(), make_error_code(error::expected_token)) << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Number, IntegerValueReturnsAnError) {
  using testing::Return;
  auto const erc = make_error_code(std::errc::io_error);
  EXPECT_CALL(mock_.callbacks, integer_value(10)).Times(1).WillOnce(Return(erc));
  parser p{mock_.proxy};
  p.input(u8"10"sv).eof();
  EXPECT_EQ(p.last_error(), erc) << "Real error was: " << p.last_error().message();
}

// NOLINTNEXTLINE
TEST_F(Number, FloatValueReturnsAnError) {
  using testing::Return;
  auto const erc = make_error_code(std::errc::io_error);
  EXPECT_CALL(mock_.callbacks, float_value(0.1)).Times(1).WillOnce(Return(erc));
  parser p{mock_.proxy};
  p.input(u8"0.1"sv).eof();
  EXPECT_EQ(p.last_error(), erc) << "Real error was: " << p.last_error().message();
}

// An exception thrown by the backend must reach the caller whether the number is ended by the character that follows it
// or by the end of the input.

// NOLINTNEXTLINE
TEST_F(Number, IntegerValueThrows) {
  using testing::Throw;
  EXPECT_CALL(mock_.callbacks, integer_value(10)).Times(1).WillOnce(Throw(std::runtime_error{"integer"}));
  parser p{mock_.proxy};
  EXPECT_THROW(p.input(u8"10 "sv), std::runtime_error);
}

// NOLINTNEXTLINE
TEST_F(Number, IntegerValueThrowsAtEof) {
  using testing::Throw;
  EXPECT_CALL(mock_.callbacks, integer_value(10)).Times(1).WillOnce(Throw(std::runtime_error{"integer"}));
  parser p{mock_.proxy};
  p.input(u8"10"sv);
  EXPECT_THROW(p.eof(), std::runtime_error);
}

// NOLINTNEXTLINE
TEST_F(Number, FloatValueThrows) {
  using testing::Throw;
  EXPECT_CALL(mock_.callbacks, float_value(0.1)).Times(1).WillOnce(Throw(std::runtime_error{"float"}));
  parser p{mock_.proxy};
  EXPECT_THROW(p.input(u8"0.1 "sv), std::runtime_error);
}

// NOLINTNEXTLINE
TEST_F(Number, FloatValueThrowsAtEof) {
  using testing::Throw;
  EXPECT_CALL(mock_.callbacks, float_value(0.1)).Times(1).WillOnce(Throw(std::runtime_error{"float"}));
  parser p{mock_.proxy};
  p.input(u8"0.1"sv);
  EXPECT_THROW(p.eof(), std::runtime_error);
}

// Input that ends before the number is complete.

// NOLINTNEXTLINE
TEST_F(Number, EndsAfterDecimalPoint) {
  parser p{mock_.proxy};
  p.input(u8"1."sv).eof();
  EXPECT_EQ(p.last_error(), make_error_code(error::number_out_of_range))
      << "Real error was: " << p.last_error().message();
}
// NOLINTNEXTLINE
TEST_F(Number, EndsAfterExponentMark) {
  parser p{mock_.proxy};
  p.input(u8"1e"sv).eof();
  EXPECT_EQ(p.last_error(), make_error_code(error::number_out_of_range))
      << "Real error was: " << p.last_error().message();
}
// NOLINTNEXTLINE
TEST_F(Number, EndsAfterExponentSign) {
  parser p{mock_.proxy};
  p.input(u8"1e+"sv).eof();
  EXPECT_EQ(p.last_error(), make_error_code(error::number_out_of_range))
      << "Real error was: " << p.last_error().message();
}

// Values that cannot take the fast path (the significand or the power of ten is not exact in a double) and are
// converted using exact integer arithmetic.

// NOLINTNEXTLINE
TEST_F(Number, PowerOfTenAboveTheFastPathLimit) {
  // 10^23 needs 5^23, which is larger than 2^53: one 5^13 step and one 5^10 step.
  EXPECT_CALL(mock_.callbacks, float_value(1e23)).Times(1);
  parser p{mock_.proxy};
  p.input(u8"1e23"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}
// NOLINTNEXTLINE
TEST_F(Number, HalfwayRoundsDownToEven) {
  // 2^53 + 1 lies halfway between 2^53 and 2^53 + 2.
  EXPECT_CALL(mock_.callbacks, float_value(9007199254740992.0)).Times(1);
  parser p{mock_.proxy};
  p.input(u8"9007199254740993.0"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}
// NOLINTNEXTLINE
TEST_F(Number, HalfwayRoundsUpToEven) {
  // 2^53 + 3 lies halfway between 2^53 + 2 and 2^53 + 4.
  EXPECT_CALL(mock_.callbacks, float_value(9007199254740996.0)).Times(1);
  parser p{mock_.proxy};
  p.input(u8"9007199254740995.0"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}
// NOLINTNEXTLINE
TEST_F(Number, Subnormal) {
  EXPECT_CALL(mock_.callbacks, float_value(1e-310)).Times(1);
  parser p{mock_.proxy};
  p.input(u8"1e-310"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}
// NOLINTNEXTLINE
TEST_F(Number, SmallestSubnormal) {
  EXPECT_CALL(mock_.callbacks, float_value(std::numeric_limits<double>::denorm_min())).Times(1);
  parser p{mock_.proxy};
  p.input(u8"5e-324"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}
// NOLINTNEXTLINE
TEST_F(Number, BelowHalfTheSmallestSubnormalRoundsToZero) {
  // Too close to the smallest subnormal to be rejected without doing the conversion.
  EXPECT_CALL(mock_.callbacks, float_value(0.0)).Times(1);
  parser p{mock_.proxy};
  p.input(u8"2e-324"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}
// NOLINTNEXTLINE
TEST_F(Number, LargestDouble) {
  EXPECT_CALL(mock_.callbacks, float_value(std::numeric_limits<double>::max())).Times(1);
  parser p{mock_.proxy};
  p.input(u8"1.7976931348623157e308"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}
// NOLINTNEXTLINE
TEST_F(Number, JustAboveTheLargestDoubleOverflows) {
  // Too close to the largest double to be rejected without doing the conversion.
  parser p{mock_.proxy};
  p.input(u8"1.8e308"sv).eof();
  EXPECT_EQ(p.last_error(), make_error_code(error::number_out_of_range))
      << "Real error was: " << p.last_error().message();
}
// NOLINTNEXTLINE
TEST_F(Number, TooManyDigitsBesideAHalfwayPointIsAnError) {
  // 1 + 2^-53 (1.00000000000000011102230246251565404236316680908203125) is halfway between 1 and the next double.
  // Only the first 38 significant digits are retained, and the halfway point lies between them and the next
  // 38-digit value, so the correct rounding cannot be known.
  parser p{mock_.proxy};
  p.input(u8"1.00000000000000011102230246251565404237"sv).eof();
  EXPECT_EQ(p.last_error(), make_error_code(error::number_out_of_range))
      << "Real error was: " << p.last_error().message();
}
// NOLINTNEXTLINE
TEST_F(Number, TooManyDigitsAwayFromAHalfwayPoint) {
  // The digits dropped beyond the 38th cannot change the result.
  EXPECT_CALL(mock_.callbacks, float_value(0.1)).Times(1);
  parser p{mock_.proxy};
  p.input(u8"0.1000000000000000000000000000000000000000001"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}

struct policy_common : public peejay::default_policies {
  static constexpr auto max_length = std::size_t{20};
  static constexpr auto max_stack_depth = std::size_t{6};
};

template <int Bits> struct limits {};
template <> struct limits<64> {
  struct policy : policy_common {
    using integer_type = std::int64_t;
  };

  // Note that I hard-wire the numbers here rather than just using
  // numeric_limits<> so that  we've got a reference for the string constants
  // below.
  static constexpr auto int_max = INT64_C(9223372036854775807);
  static_assert(int_max == std::numeric_limits<std::int64_t>::max(),
                "Hard-wired signed 64-bit max value seems to be incorrect");
  static constexpr auto int_max_str = u8"9223372036854775807";   // string equivalent of int_max.
  static constexpr auto int_overflow = u8"9223372036854775808";  // uint_max plus 1.

  // The literal "most negative int" cannot be written in C++. Integer constants
  // are formed by building an unsigned integer and then applying unary minus.
  static constexpr auto int_min = -(INT64_C(9'223'372'036'854'775'807)) - 1;
  static_assert(int_min == std::numeric_limits<std::int64_t>::min(),
                "Hard-wired signed 64-bit min value seems to be incorrect");
  static constexpr auto int_min_str = u8"-9223372036854775808";
  static constexpr auto int_underflow = u8"-9223372036854775809";  // int_min minus 1.
};

template <> struct limits<32> {
  struct policy : policy_common {
    using integer_type = std::int32_t;
  };

  // Note that I hard-wire the numbers here rather than just using
  // numeric_limits<> so that  we've got a reference for the string constants
  // below.
  static constexpr auto int_max = INT32_C(2'147'483'647);
  static_assert(int_max == std::numeric_limits<std::int32_t>::max(),
                "Hard-wired signed 32-bit max value seems to be incorrect");
  static constexpr auto int_max_str = u8"2147483647";   // string equivalent of int_max.
  static constexpr auto int_overflow = u8"2147483648";  // int_max plus 1.

  // The literal "most negative int" cannot be written in C++. Integer constants
  // are formed by building an unsigned integer and then applying unary minus.
  static constexpr auto int_min = -(INT32_C(2'147'483'647)) - 1;
  static_assert(int_min == std::numeric_limits<std::int32_t>::min(),
                "Hard-wired signed 32-bit min value seems to be incorrect");
  static constexpr auto int_min_str = u8"-2147483648";
  static constexpr auto int_underflow = u8"-2147483649";  // int_min minus 1.
};

template <> struct limits<16> {
  struct policy : policy_common {
    using integer_type = std::int16_t;
  };

  // Note that I hard-wire the numbers here rather than just using
  // numeric_limits<> so that  we've got a reference for the string constants
  // below.
  static constexpr auto int_max = UINT16_C(32767);
  static_assert(int_max == std::numeric_limits<std::int16_t>::max(),
                "Hard-wired signed 16-bit max value seems to be incorrect");
  static constexpr auto int_max_str = u8"32767";   // string equivalent of uint_max.
  static constexpr auto int_overflow = u8"32768";  // uint_max plus 1.

  // The literal "most negative int" cannot be written in C++. Integer constants
  // are formed by building an unsigned integer and then applying unary minus.
  static constexpr auto int_min = -(INT16_C(32767)) - 1;
  static_assert(int_min == std::numeric_limits<std::int16_t>::min(),
                "Hard-wired signed 16-bit min value seems to be incorrect");
  static constexpr auto int_min_str = u8"-32768";
  static constexpr auto int_underflow = u8"-32769";  // int_min minus 1.
};

template <typename TypeParam> class NumberLimits : public testing::Test {
protected:
  static constexpr int bits_param = TypeParam();
  using policy = limits<bits_param>::policy;
  mockable_callbacks<policy> mock_;
};

using Sizes =
    testing::Types<std::integral_constant<int, 16>, std::integral_constant<int, 32>, std::integral_constant<int, 64>>;
TYPED_TEST_SUITE(NumberLimits, Sizes, );

// NOLINTNEXTLINE
TYPED_TEST(NumberLimits, IntMax) {
  constexpr auto bits = TypeParam();
  assert(limits<bits>::int_max_str == to_u8string(limits<bits>::int_max) &&
         "The hard-wired unsigned max string seems to be incorrect");
  EXPECT_CALL(TestFixture::mock_.callbacks, integer_value(limits<bits>::int_max)).Times(1);
  auto p = make_parser(TestFixture::mock_.proxy);
  input(p, std::u8string_view{limits<bits>::int_max_str}).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}
// NOLINTNEXTLINE
TYPED_TEST(NumberLimits, IntMin) {
  constexpr auto bits = TypeParam();
  assert(limits<bits>::int_min_str == to_u8string(limits<bits>::int_min) &&
         "The hard-wired signed min string seems to be incorrect");
  EXPECT_CALL(TestFixture::mock_.callbacks, integer_value(limits<bits>::int_min)).Times(1);
  auto p = make_parser(TestFixture::mock_.proxy);
  input(p, std::u8string_view{limits<bits>::int_min_str}).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}
// NOLINTNEXTLINE
TYPED_TEST(NumberLimits, IntegerPositiveOverflow) {
  constexpr auto bits = TypeParam();
  auto p = make_parser(TestFixture::mock_.proxy);
  EXPECT_CALL(TestFixture::mock_.callbacks, float_value(static_cast<double>(limits<bits>::int_max) + 1.0)).Times(1);
  input(p, std::u8string_view{limits<bits>::int_overflow}).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}
// NOLINTNEXTLINE
TYPED_TEST(NumberLimits, IntegerNegativeOverflow1) {
  auto p = make_parser(TestFixture::mock_.proxy);
  EXPECT_CALL(TestFixture::mock_.callbacks, float_value(-1.2312312312312312e+29)).Times(1);
  p.input(u8"-123123123123123123123123123123"sv).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}
// NOLINTNEXTLINE
TYPED_TEST(NumberLimits, IntegerNegativeOverflow2) {
  constexpr auto bits = TypeParam();
  auto p = make_parser(TestFixture::mock_.proxy);
  EXPECT_CALL(TestFixture::mock_.callbacks, float_value(limits<bits>::int_min - 1.0)).Times(1);
  input(p, std::u8string_view{limits<bits>::int_underflow}).eof();
  EXPECT_FALSE(p.has_error()) << "Real error was: " << p.last_error().message();
}

struct no_float_policy : public peejay::default_policies {
  using float_type = peejay::no_float_type;
};

TEST(NumberFloat, NoFloatDecimalPoint) {
  using mocks = mock_json_callbacks<no_float_policy>;
  StrictMock<mocks> callbacks;
  callbacks_proxy<mocks> proxy{callbacks};

  auto p = make_parser(proxy);
  p.input(u8"1.2"sv).eof();
  EXPECT_EQ(p.last_error(), make_error_code(error::number_out_of_range))
      << "Real error was: " << p.last_error().message();
}

TEST(NumberFloat, NoFloatExponent) {
  using mocks = mock_json_callbacks<no_float_policy>;
  StrictMock<mocks> callbacks;
  callbacks_proxy<mocks> proxy{callbacks};

  auto p = make_parser(proxy);
  p.input(u8"1e30"sv).eof();
  EXPECT_EQ(p.last_error(), make_error_code(error::number_out_of_range))
      << "Real error was: " << p.last_error().message();
}

struct long_double_policy : public peejay::default_policies {
  using float_type = long double;
};

TEST(NumberFloat, LongDouble) {
  using mocks = mock_json_callbacks<long_double_policy>;
  StrictMock<mocks> callbacks;
  callbacks_proxy<mocks> proxy{callbacks};
  EXPECT_CALL(callbacks, float_value(1.2L)).Times(1);

  auto p = make_parser(proxy);
  p.input(u8"1.2"sv).eof();
  EXPECT_FALSE(p.last_error()) << "Real error was: " << p.last_error().message();
}

TEST(NumberFloat, LongDoubleRoundingCarriesOutOfTheMantissa) {
  if constexpr (std::numeric_limits<long double>::digits != 64) {
    GTEST_SKIP() << "long double does not have a 64-bit mantissa";
  } else {
    using mocks = mock_json_callbacks<long_double_policy>;
    StrictMock<mocks> callbacks;
    callbacks_proxy<mocks> proxy{callbacks};
    // 2^64 - 0.5 is halfway between 2^64 - 1 (odd) and 2^64, so rounding to even carries out of the 64-bit mantissa.
    EXPECT_CALL(callbacks, float_value(18446744073709551616.0L)).Times(1);

    auto p = make_parser(proxy);
    p.input(u8"18446744073709551615.5"sv).eof();
    EXPECT_FALSE(p.last_error()) << "Real error was: " << p.last_error().message();
  }
}

#if PEEJAY_HAVE_INT128
struct int128_policy : public peejay::default_policies {
  using integer_type = __int128;
};

TEST(NumberInt128, LongDouble) {
  using mocks = mock_json_callbacks<int128_policy>;
  StrictMock<mocks> callbacks;
  callbacks_proxy<mocks> proxy{callbacks};

  constexpr auto expected = []() -> __int128 {
    __int128 v = 1234567890;
    v *= 10000000000;
    v += 1234567890;
    v *= 10000000000;
    v += 1234567890;
    return v;
  }();
  EXPECT_CALL(callbacks, integer_value(expected)).Times(1);

  auto p = make_parser(proxy);
  p.input(u8"123456789012345678901234567890"sv).eof();
  EXPECT_FALSE(p.last_error()) << "Real error was: " << p.last_error().message();
}
#endif  // PEEJAY_HAVE_INT128

constexpr bool is_interesting_first(char8_t const c) {
  return c == '-' || (c > '0' && c <= '9');
}
constexpr bool is_float_char(char8_t const c) {
  return c == '.' || c == 'e' || c == 'E';
}
static_assert(!is_interesting_first('\0'));
static_assert(!is_float_char('\0'));

template <typename Integer>
struct integer_fuzz_policies : peejay::default_policies {
  static constexpr std::size_t max_length = 0;
  static constexpr std::size_t max_stack_depth = 1;
  using integer_type = Integer;
  using float_type = peejay::no_float_type;
};

template <typename Integer>
void IntegerMatchesFromChars(std::u8string const& input) {
  using testing::AnyOf;
  using testing::Return;

  if (input.empty() || input.starts_with(u8"-0") || !is_interesting_first(input.front()) ||
      std::ranges::find_if(input, is_float_char) != std::end(input)) {
    return;
  }

  auto expected = Integer{0};
  auto const* const first = reinterpret_cast<char const*>(input.data());
  std::from_chars_result const fcr = std::from_chars(first, first + input.size(), expected, 10);

  mockable_callbacks<integer_fuzz_policies<Integer>> mock;
  if (fcr.ec == std::errc{}) {
    EXPECT_CALL(mock.callbacks, integer_value(expected)).Times(1).WillOnce(Return(std::error_code{}));
  }

  peejay::parser p = peejay::make_parser(mock.proxy);
  p.input(input).eof();
  using enum peejay::error;
  EXPECT_THAT(p.last_error(),
              AnyOf(std::error_code{}, make_error_code(number_out_of_range), make_error_code(unexpected_extra_input),
                    make_error_code(expected_digits), make_error_code(unrecognized_token)));
}
TEST(NumberFuzz, Ten) {
  IntegerMatchesFromChars<long>(u8"10");
}
TEST(NumberFuzz, IgnoresNonInteger) {
  IntegerMatchesFromChars<long>(u8"1.5");
}
#if defined(PEEJAY_FUZZTEST) && PEEJAY_FUZZTEST
constexpr auto IntegerMatchesFromCharsShort = IntegerMatchesFromChars<short>;
FUZZ_TEST(NumberFuzz, IntegerMatchesFromCharsShort);
constexpr auto IntegerMatchesFromCharsInt = IntegerMatchesFromChars<int>;
FUZZ_TEST(NumberFuzz, IntegerMatchesFromCharsInt);
constexpr auto IntegerMatchesFromCharsLong = IntegerMatchesFromChars<long>;
FUZZ_TEST(NumberFuzz, IntegerMatchesFromCharsLong);
constexpr auto IntegerMatchesFromCharsLongLong = IntegerMatchesFromChars<long long>;
FUZZ_TEST(NumberFuzz, IntegerMatchesFromCharsLongLong);
#endif  // PEEJAY_FUZZTEST

template <typename Float>
struct float_fuzz_policies : peejay::default_policies {
  static constexpr std::size_t max_length = 0;
  static constexpr std::size_t max_stack_depth = 1;
  using integer_type = long;
  using float_type = Float;
};

bool input_is_reasonable(std::u8string const& input) {
  auto it = std::begin(input);
  auto end = std::end(input);
  auto st = peejay::details::state::number_start;
  for (; it != end; ++it) {
    auto const code = peejay::details::number_grammar::next(st, *it);
    if (!peejay::details::number_grammar::is_state(code)) {
      break;
    }
    st = static_cast<peejay::details::state>(code);
  }
  return it == end && peejay::details::number_grammar::complete(st);
}

template <typename Float>
Float str_to_float(char const * str);
template <>
float str_to_float<float>(char const * str) {
  char * remaining = nullptr;
  return std::strtof(str, &remaining);
}
template <>
double str_to_float<double>(char const * str) {
  char * remaining = nullptr;
  return std::strtod(str, &remaining);
}
template<typename Float> auto matcher(Float expected);
template<> auto matcher<float>(float const expected) { return testing::FloatEq(expected); }
template<> auto matcher<double>(double const expected) { return testing::DoubleEq(expected); }

template <typename Float>
void FloatMatchesStrToD(std::u8string const& input) {
  using testing::Return;

  if (input.empty()) {
    return;
  }
  if (!input_is_reasonable(input) || input.find_first_of(u8".eE") == std::u8string::npos) {
    return;
  }

  mockable_callbacks<float_fuzz_policies<Float>> mock;
  auto const expected = str_to_float<Float>(reinterpret_cast<char const *>(input.c_str()));

  auto erc = std::error_code{};
  if (std::isfinite(expected)) {
    EXPECT_CALL(mock.callbacks, float_value(matcher<Float>(expected))).Times(1).WillOnce(Return(std::error_code{}));
  } else {
    erc = make_error_code(error::number_out_of_range);
  }

  peejay::parser p = peejay::make_parser(mock.proxy);
  p.input(input).eof();
  EXPECT_THAT(p.last_error(), erc);
}
TEST(NumberFuzz, ThreePointOneFourFloat) {
  FloatMatchesStrToD<float>(u8"3.14");
}
TEST(NumberFuzz, ThreePointOneFourDouble) {
  FloatMatchesStrToD<double>(u8"3.14");
}
// The harness ignores inputs that strtod() and the parser would not agree to treat as a floating-point number.
TEST(NumberFuzz, IgnoresEmptyInput) {
  FloatMatchesStrToD<double>(u8"");
}
TEST(NumberFuzz, IgnoresInputThatIsNotANumber) {
  FloatMatchesStrToD<double>(u8"1.5x");
}
TEST(NumberFuzz, IgnoresEmbeddedNul) {
  FloatMatchesStrToD<double>(
      std::u8string{u8"1.5\0"
                    u8"1",
                    5});
}
TEST(NumberFuzz, IgnoresInteger) {
  FloatMatchesStrToD<double>(u8"12");
}
TEST(NumberFuzz, Match1) {
  FloatMatchesStrToD<double>(u8"1111111110000000000000000000.0");
}
TEST(NumberFuzz, Match2) {
  FloatMatchesStrToD<double>(u8"1E-400");
}
TEST(NumberFuzz, Match3) {
  FloatMatchesStrToD<double>(u8"1E1000");
}
TEST(NumberFuzz, Match4) {
  FloatMatchesStrToD<double>(u8"200000003150199999999999999999999999991000100000000000000000000000000000000000000000000100000000100000000200000010000010000000000000000000000000000000100000000000000000000020100000000000000000001000000000000000010100010000000000000000000000000000000000000000000000000000000100000000000000010000001000000010000010000000000000000000100E-314");
}
TEST(NumberFuzz, Match5) {
  auto input = u8" "s;
  input.at(0) = static_cast<char8_t>(0x85);
  FloatMatchesStrToD<double>(input);
}
#if defined(PEEJAY_FUZZTEST) && PEEJAY_FUZZTEST
constexpr auto FloatMatchesDouble = FloatMatchesStrToD<double>;
FUZZ_TEST(NumberFuzz, FloatMatchesDouble);
constexpr auto FloatMatchesFloat = (FloatMatchesStrToD<float>);
FUZZ_TEST(NumberFuzz, FloatMatchesFloat);
#endif
}  // end of anonymous namespace
