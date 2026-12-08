#include "UpscaleMode.hpp"
#include "prx/libSceNKWebKit/include/InventoryExports.hpp"
#include "prx/libScePad/include/InputMapping.hpp"

#include <cfenv>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <new>
#include <string>
#include <string_view>
#include <utility>


static bool injectFailure;
static bool copyingToken;
static bool failedCopy;
static std::size_t minimumAllocation;

#undef fesetenv
int ObserveFloatingEnvironment(const std::fenv_t* environment) {
    copyingToken = injectFailure && environment == FE_DFL_ENV;
    return std::fesetenv(environment);
}

void* operator new(std::size_t size) {
    if (copyingToken && size >= minimumAllocation) {
        failedCopy = true;
        throw std::bad_alloc();
    }
    if (void* memory = std::malloc(size ? size : 1)) return memory;
    throw std::bad_alloc();
}

void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }

template <typename T>
constexpr bool HasFromChars = requires(const char* start, T& value) { std::from_chars(start, start, value); };
static_assert(!HasFromChars<float> && !HasFromChars<double>);

void arm(std::size_t size) {
    minimumAllocation = size;
    failedCopy = false;
    injectFailure = true;
}

void disarm() {
    injectFailure = false;
    copyingToken = false;
}

bool writeConfig(const char* path, const std::string& contents) {
    std::ofstream output(path, std::ios::binary);
    output.write(contents.data(), static_cast<std::streamsize>(contents.size()));
    output.close();
    return output.good();
}

int fsr(bool enabled) {
    const std::string sharpness = "0.8" + std::string(16384, '0');
    if ((enabled ? setenv("ANYPS5_UPSCALE", "fsr", 1) : unsetenv("ANYPS5_UPSCALE")) != 0 || setenv("ANYPS5_FSR_SHARPNESS", sharpness.c_str(), 1) != 0) return 1;
    arm(sharpness.size());
    const auto mode = AgcDriver::SelectUpscaleMode(std::getenv("ANYPS5_UPSCALE"), std::getenv("ANYPS5_FSR_SHARPNESS"));
    disarm();
    if (failedCopy || mode.fsr != enabled || mode.sharpness != 0.8f) return 2;
    std::printf("FSR-%s used the environment decimal without a token allocation\n", enabled ? "on" : "off");
    return 0;
}

int startup(const char* path) {
    const std::string config = "\tMouseSensitivity = 1." + std::string(16384, '0') + "  ; comment\r\nMouseCurve = 2\n";
    if (!writeConfig(path, config)) return 1;
    arm(16385);
    const auto mapping = Pad::LoadInputMapping();
    disarm();
    if (failedCopy || mapping.settings.mouseSensitivity != 1.0 || mapping.settings.mouseCurve != 2.0) return 2;
    std::puts("Pad startup loaded the decimal and subsequent setting without a token allocation");
    return 0;
}

int reload(const char* path) {
    if (!writeConfig(path, "MouseSensitivity = 3\n")) return 1;
    Pad::InputMappingStore store(Pad::LoadInputMapping());
    Pad::InputMappingWatch watch(Pad::InputMappingFileStamp({}));
    const std::string replacement = "MouseSensitivity = 1." + std::string(16384, '0') + "\n";
    if (!writeConfig(path, replacement)) return 1;
    const auto stamp = Pad::InputMappingFileStamp({});
    if (watch.Poll(stamp) || !watch.Poll(stamp)) return 2;

    Pad::InputConfiguration configuration;
    std::string error;
    arm(16385);
    const bool loaded = Pad::TryLoadInputMapping({}, configuration, error);
    disarm();
    if (loaded) store.Publish(std::move(configuration));

    const auto active = store.Snapshot();
    if (failedCopy && !loaded && active->settings.mouseSensitivity == 3.0 && !watch.Poll(stamp)) {
        std::puts("Pad watcher consumed the settled stamp but the token allocation blocked publication");
        return 5;
    }
    if (failedCopy || !loaded || store.Generation() != 1 || active->settings.mouseSensitivity != 1.0 || watch.Poll(stamp)) return 3;
    std::puts("Pad watcher published the new mapping on the settled stamp without a token allocation");
    return 0;
}

int embeddedNull(const char* path) {
    std::string invalid = "MouseCurve = 2";
    invalid.push_back('\0');
    invalid += "value\n";
    if (!writeConfig(path, invalid)) return 1;
    Pad::InputConfiguration existing;
    existing.settings.mouseCurve = 3.0;
    std::string error;
    if (Pad::TryLoadInputMapping({}, existing, error) || existing.settings.mouseCurve != 3.0 || error.find("mouse curve") == std::string::npos) return 2;
    std::puts("Pad rejects an embedded NUL and retains the old setting");
    return 0;
}

int webkit() {
    const std::string number = "0.8" + std::string(96, '1');
    bool ok = false;
    arm(96);
    const auto numberAsDouble = _ZN3WTF18charactersToDoubleEPKhmPb(reinterpret_cast<const unsigned char*>(number.data()), number.size(), &ok);
    disarm();
    if (failedCopy || !ok || numberAsDouble < 0.81 || numberAsDouble > 0.82) return 2;
    std::puts("WebKit parsed the owned decimal without a token allocation");
    return 0;
}

int main(int argc, char** argv) {
    if (argc != 3 || setenv("ANYPS5_INPUT_CONFIG", argv[2], 1) != 0) return 4;
    const std::string_view scenario(argv[1]);
    try {
        if (scenario == "fsr-off" || scenario == "fsr-on") return fsr(scenario == "fsr-on");
        if (scenario == "startup") return startup(argv[2]);
        if (scenario == "reload") return reload(argv[2]);
        if (scenario == "embedded-nul") return embeddedNull(argv[2]);
        if (scenario == "webkit") return webkit();
    } catch (const std::bad_alloc&) {
        disarm();
        if (!failedCopy) return 3;
        std::fprintf(stderr, "A token allocation interrupted %s\n", argv[1]);
        return 5;
    }
    return 4;
}
