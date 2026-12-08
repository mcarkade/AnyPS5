#include "DecimalFloat.hpp"

#include <bit>
#include <cerrno>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>

template <class T>
concept HasFloatingFromChars = requires(T& value, const char* text) {
    std::from_chars(text, text, value);
};

#ifdef EXPECT_FALLBACK
static_assert(!HasFloatingFromChars<float> && !HasFloatingFromChars<double>);
#else
static_assert(HasFloatingFromChars<float> && HasFloatingFromChars<double>);
#endif

static int checks;
#define CHECK(condition) do { ++checks; if (!(condition)) throw std::runtime_error(#condition); } while (false)

template <class T>
static void invalid(std::string_view text) {
    T value = 42;
    CHECK(DecimalFloat::ParseTerminated(std::string(text), value) == std::errc::invalid_argument);
    CHECK(value == 42);
}

template <class T>
static void range(std::string_view text) {
    T value = 42;
    CHECK(DecimalFloat::ParseTerminated(std::string(text), value) == std::errc::result_out_of_range);
    CHECK(value == 42);
}

template <class T>
static void grammar() {
    for (std::string_view text : {"", ".", "-", "--1", "-+1", "+1", " 1", "1 ", "0x1", "-0X1", "NaN", "-inf", "1,5",
                                  "1e", "1e+", "1e-+1", "1..5", ".e1", "1e999999x", "1e-999999x", "1d2"}) {
        invalid<T>(text);
    }
    invalid<T>(std::string_view("1\0.5", 4));
    range<T>("1e999999");
    range<T>("-1e999999");
    range<T>("1e-999999");
    range<T>("-1e-999999");
    T value = 42;
    CHECK(DecimalFloat::ParseTerminated("-0.00e999999", value) == std::errc{});
    CHECK(value == 0 && std::signbit(value));
    CHECK(DecimalFloat::ParseTerminated(".5e+1", value) == std::errc{});
    CHECK(value == 5);
    const char unterminated[] = {'2', '.', '5', 'x'};
    CHECK(DecimalFloat::ParseTerminated(std::string(unterminated, 3), value) == std::errc{});
    CHECK(value == 2.5);
}

#ifdef EXPECT_FALLBACK
static void fallback_environment() {
    CHECK(std::fesetround(FE_UPWARD) == 0);
    CHECK(std::feclearexcept(FE_ALL_EXCEPT) == 0);
    CHECK(std::feraiseexcept(FE_DIVBYZERO) == 0);
    const int expectedExceptions = std::fetestexcept(FE_ALL_EXCEPT);
    for (const auto text : {"1.000000059604644775390625", "1e-99999", "1e99999", "1.5x"}) {
        float value = 42;
        errno = EDOM;
        const auto status = DecimalFloat::ParseTerminated(std::string(text), value);
        CHECK(errno == EDOM);
        CHECK(std::fegetround() == FE_UPWARD);
        CHECK(std::fetestexcept(FE_ALL_EXCEPT) == expectedExceptions);
        if (std::string_view(text).ends_with("390625")) {
            CHECK(status == std::errc{} && value == 1.0f);
        } else {
            CHECK(status != std::errc{} && value == 42);
        }
    }
    CHECK(std::fesetenv(FE_DFL_ENV) == 0);
}
#else
template <class T>
static void compare_random(std::string_view text) {
    T native = 42;
    T fallback = 42;
    const auto nativeError = DecimalFloat::ParseTerminated(std::string(text), native);
    const auto fallbackError = DecimalFloat::Detail::ParseFallback(text, fallback);
    CHECK(nativeError == fallbackError);
    using Bits = std::conditional_t<sizeof(T) == 4, uint32_t, uint64_t>;
    CHECK(std::bit_cast<Bits>(native) == std::bit_cast<Bits>(fallback));
}

static void differential() {
    std::mt19937 random(413);
    for (int test = 0; test < 12000; ++test) {
        std::string text = random() & 1 ? "-" : "";
        const unsigned point = random() % 80;
        for (unsigned digit = 0; digit < 80; ++digit) {
            if (digit == point) text += '.';
            text += '0' + random() % 10;
        }
        text += "e" + std::to_string(static_cast<int>(random() % 780) - 500);
        compare_random<float>(text);
        compare_random<double>(text);
    }
}
#endif

int main() {
#ifdef EXPECT_FALLBACK
    fallback_environment();
#endif
    grammar<float>();
    grammar<double>();
#ifndef EXPECT_FALLBACK
    differential();
#endif
    std::cout << checks << " direct helper checks passed\n";
}
