#include <cerrno>
#include <cfenv>
#include <clocale>
#include <cstdio>
#include <cstring>
#include <locale.h>
#include <stdexcept>
#include "prx/libSceNKWebKit/include/CacheControlExports.hpp"
#include "prx/libSceNKWebKit/include/HttpHeaderMapExports.hpp"
#include "prx/libSceNKWebKit/include/ResourceResponseExports.hpp"

static unsigned attempts;

[[maybe_unused]] static locale_t RejectLocale(int, const char*, locale_t) {
    ++attempts;
    errno = ENOMEM;
    return nullptr;
}

#define newlocale RejectLocale
#include "DecimalFloat.hpp"
#undef newlocale

#include "prx/libSceNKWebKit/CharactersToNumber.cpp"

using NKWebKit::HttpAbi::CommonHeader;
using NKWebKit::HttpAbi::HTTPHeaderMap;
using NKWebKit::HttpAbi::HTTPHeaderName;
using NKWebKit::WebCoreAbi::ResourceResponseBase;
using NKWebKit::WtfAbi::String;
using NKWebKit::WtfAbi::StringImpl;

void NKWebKit::WtfAbi::Release(StringImpl*) {}

extern "C" String APS5_VABI _ZNK7WebCore13HTTPHeaderMap3getENS_14HTTPHeaderNameE(const HTTPHeaderMap* map, HTTPHeaderName name) {
    for (unsigned index = 0; index < map->common.size; ++index) {
        const auto& entry = map->common.buffer[index];
        if (entry.key == name) return String(entry.value.impl);
    }
    return {};
}

static bool CheckHeaders(const char* label, bool wide) {
    static constexpr char control[] = "no-store,max-age=60.5,must-revalidate";
    static constexpr char16_t wideControl[] = u"no-store,max-age=60.5,must-revalidate";
    static constexpr char age[] = "12.5";
    static constexpr char16_t wideAge[] = u"12.5";
    StringImpl controlValue{1, sizeof(control) - 1, wide ? static_cast<const void*>(wideControl) : control, wide ? 0u : 4u};
    StringImpl ageValue{1, sizeof(age) - 1, wide ? static_cast<const void*>(wideAge) : age, wide ? 0u : 4u};
    CommonHeader entries[]{{HTTPHeaderName::CacheControl, String(&controlValue)}, {HTTPHeaderName::Age, String(&ageValue)}};
    ResourceResponseBase response{};
    response.httpHeaderFields = {{entries, 2, 2}, {nullptr, 0, 0}};
    bool cacheReturned = false;
    bool ageReturned = false;
    try {
        const auto result = _ZN7WebCore27parseCacheControlDirectivesERKNS_13HTTPHeaderMapE(response.httpHeaderFields);
        cacheReturned = result.noStore && result.mustRevalidate && result.maxAge == 60.5;
    } catch (const std::runtime_error& failure) {
        std::printf("%s cache setup failure: %s\n", label, failure.what());
    }
    try {
        const auto result = _ZNK7WebCore20ResourceResponseBase3ageEv(&response);
        ageReturned = result.hasValue && result.seconds == 12.5;
    } catch (const std::runtime_error& failure) {
        std::printf("%s age setup failure: %s\n", label, failure.what());
    }
    std::printf("%s width=%s cache_returned=%d age_returned=%d newlocale_attempts=%u\n",
                label, wide ? "16" : "8", cacheReturned, ageReturned, attempts);
    return cacheReturned && ageReturned;
}

int main() {
    if (!std::setlocale(LC_NUMERIC, "C")) return 2;
    const bool defaultEight = CheckHeaders("C", false);
    const bool defaultWide = CheckHeaders("C", true);
    const auto german = newlocale(LC_NUMERIC_MASK, "de_DE.UTF-8", nullptr);
    if (!german) return 2;
    const auto previous = uselocale(german);
    if (!previous || std::strcmp(std::localeconv()->decimal_point, ",") != 0) return 2;
    if (std::fesetround(FE_UPWARD) != 0 || std::feclearexcept(FE_ALL_EXCEPT) != 0
        || std::feraiseexcept(FE_DIVBYZERO) != 0) return 2;
    errno = EDOM;
    const bool germanEight = CheckHeaders("de_DE.UTF-8", false);
    const bool germanWide = CheckHeaders("de_DE.UTF-8", true);
    const bool statePreserved = errno == EDOM && std::fegetround() == FE_UPWARD
        && std::fetestexcept(FE_ALL_EXCEPT) == FE_DIVBYZERO && std::strcmp(std::localeconv()->decimal_point, ",") == 0;
    uselocale(previous);
    freelocale(german);
    std::printf("host_state_preserved=%d newlocale_attempts=%u\n", statePreserved, attempts);
    return !(defaultEight && defaultWide && germanEight && germanWide && statePreserved && attempts == 0);
}
