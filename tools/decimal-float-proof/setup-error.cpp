#include <cfenv>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string_view>
#include <typeinfo>

enum class Failure { None, CaptureEnvironment, SetEnvironment };

static Failure pending;
static unsigned failures;

static bool failOnce(Failure requested) {
    if (pending != requested) return false;
    pending = Failure::None;
    ++failures;
    return true;
}

int ProbeGetEnvironment(std::fenv_t* environment) {
    return failOnce(Failure::CaptureEnvironment) ? 1 : std::fegetenv(environment);
}

int ProbeSetEnvironment(const std::fenv_t* environment) {
    return environment == FE_DFL_ENV && failOnce(Failure::SetEnvironment) ? 1 : std::fesetenv(environment);
}

namespace std {
using ::ProbeGetEnvironment;
using ::ProbeSetEnvironment;
}

#define fegetenv ProbeGetEnvironment
#define fesetenv ProbeSetEnvironment
#include "DecimalFloat.hpp"
#include "UpscaleMode.hpp"
#undef fegetenv
#undef fesetenv

template <typename T>
constexpr bool HasFromChars = requires(const char* text, T& value) {
    std::from_chars(text, text, value);
};
static_assert(!HasFromChars<float> && !HasFromChars<double>);

static void require(bool condition, const char* message) {
    if (condition) return;
    std::fprintf(stderr, "%s\n", message);
    std::exit(1);
}

static void setupFailure(Failure failure, auto invoke) {
    const unsigned before = failures;
    pending = failure;
    try {
        invoke();
        require(false, "Failed fallback setup returned a value");
    } catch (const std::runtime_error& error) {
        require(typeid(error) == typeid(std::runtime_error), "Setup must throw plain std::runtime_error");
        require(std::string_view(error.what()).find("floating-point environment") != std::string_view::npos, "Setup must identify the failed operation");
    }
    require(failures == before + 1 && pending == Failure::None, "Setup fault was not injected exactly once");
}

int main() {
    double value = 9.0;
    const auto parse = [&] { static_cast<void>(DecimalFloat::ParseTerminated("1.25", value)); };
    setupFailure(Failure::CaptureEnvironment, parse);
    setupFailure(Failure::SetEnvironment, parse);
    require(value == 9.0, "Setup failure modified the output");

    setupFailure(Failure::SetEnvironment, [] { AgcDriver::SelectUpscaleMode(nullptr, "0.8"); });
    setupFailure(Failure::SetEnvironment, [] { AgcDriver::SelectUpscaleMode("fsr", "0.8"); });

    require(DecimalFloat::ParseTerminated("1.25", value) == std::errc{} && value == 1.25,
            "Ordinary conversion did not recover after the simulated host error");
    std::puts("Injected fenv capture and reset failures threw plain runtime_error. Both FSR modes propagated setup failure.");
}
