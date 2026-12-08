#include <cerrno>
#include <cfenv>
#include <cstdio>
#include <locale.h>
#include <xlocale.h>
#include <stdexcept>
#include <string_view>

static int calls;

static locale_t InterceptNewLocale(int mask, const char* name, locale_t base) {
    if (++calls == 1) {
        std::fesetround(FE_TONEAREST);
        std::feclearexcept(FE_ALL_EXCEPT);
        errno = ENOMEM;
        return nullptr;
    }
    return newlocale(mask, name, base);
}

#define newlocale InterceptNewLocale
#include "DecimalFloat.hpp"
#undef newlocale

template <typename T>
constexpr bool HasFloatingFromChars = requires(const char* first, const char* last, T& value) {
    std::from_chars(first, last, value);
};

static_assert(!HasFloatingFromChars<double>);

static bool HostStateIntact() {
    const int savedErrno = errno;
    const int round = std::fegetround();
    const int flags = std::fetestexcept(FE_ALL_EXCEPT);
    std::fprintf(stderr, "host state errno=%d expected_errno=%d round=%d expected_round=%d flags=%x expected_flags=%x\n",
                 savedErrno, EDOM, round, FE_UPWARD, flags, FE_DIVBYZERO);
    errno = savedErrno;
    return savedErrno == EDOM && round == FE_UPWARD && flags == FE_DIVBYZERO;
}

int main() {
    if (std::fesetround(FE_UPWARD) != 0 || std::feclearexcept(FE_ALL_EXCEPT) != 0
        || std::feraiseexcept(FE_DIVBYZERO) != 0) return 2;
    errno = EDOM;
    double value = -1;
    bool distinct = false;
    int firstError = 0;
    try {
        firstError = static_cast<int>(DecimalFloat::Parse("1.25", value));
    } catch (const std::runtime_error& error) {
        distinct = std::string_view(error.what()).find("C numeric locale") != std::string_view::npos;
    }
    const bool firstState = HostStateIntact() && value == -1;
    const auto second = DecimalFloat::Parse("1.25", value);
    const bool secondState = HostStateIntact() && value == 1.25;
    const auto third = DecimalFloat::Parse("2.50", value);
    const bool cached = HostStateIntact() && value == 2.50 && calls == 2;
    const auto bad = DecimalFloat::Parse("2.5x", value);
    const bool syntax = bad == std::errc::invalid_argument && value == 2.50 && HostStateIntact();
    std::printf("first_status=%d distinct_setup=%d failure_state=%d retry_status=%d retry_state=%d cached_status=%d cached=%d init_calls=%d invalid_input_preserved=%d\n",
        firstError, distinct, firstState, static_cast<int>(second), secondState, static_cast<int>(third), cached, calls, syntax);
    return !(distinct && firstState && second == std::errc{} && secondState
        && third == std::errc{} && cached && syntax);
}
