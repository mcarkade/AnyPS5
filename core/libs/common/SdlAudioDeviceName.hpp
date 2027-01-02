#pragma once

#include <algorithm>
#include <string>
#include <string_view>

namespace SdlAudio {

inline bool IsNumberedName(std::string_view listed, std::string_view name) {
    if (listed.size() < name.size() + 4 || !listed.starts_with(name)) return false;
    const std::string_view suffix = listed.substr(name.size());
    if (!suffix.starts_with(" (") || !suffix.ends_with(')')) return false;
    return std::ranges::all_of(suffix.substr(2, suffix.size() - 3), [](char digit) { return digit >= '0' && digit <= '9'; });
}

template <typename TGetName>
std::string ListedDefaultName(const std::string& name, int deviceCount, TGetName&& getName) {
    std::string numbered;
    bool severalNumbered = false;
    for (int index = 0; index < deviceCount; ++index) {
        const char* listed = getName(index);
        if (!listed) continue;
        if (name == listed) return name;
        if (!IsNumberedName(listed, name)) continue;
        severalNumbered = !numbered.empty();
        numbered = listed;
    }
    if (severalNumbered) return {};
    return numbered.empty() ? name : numbered;
}

}
