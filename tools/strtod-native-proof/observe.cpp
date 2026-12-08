#include "prx/libc/include/Api.hpp"

#include <bit>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <xmmintrin.h>

int main() {
    const unsigned saved = _mm_getcsr();
    for (const unsigned mode : {0x1f80u, 0x9fc0u}) {
        for (const char* input : {"1e-310", "-1e-310", "0x1p-1074", "-0.0"}) {
            for (const bool guest : {false, true}) {
                _mm_setcsr(mode);
                errno = 7;
                char* end = nullptr;
                const double value = guest ? strtod_nid_postfix(input, &end) : std::strtod(input, &end);
                const int error = errno;
                const unsigned mxcsr = _mm_getcsr();
                _mm_setcsr(saved);
                std::printf("%s %s set=%04x final=%04x bits=%016llx errno=%d consumed=%td\n",
                    guest ? "guest" : "host", input, mode, mxcsr,
                    static_cast<unsigned long long>(std::bit_cast<std::uint64_t>(value)), error, end - input);
            }
        }
    }
}
