#include "prx/libSceNKWebKit/include/InventoryExports.hpp"

#include <bit>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>

static void ratio(std::string text) {
    const std::basic_string<char16_t> wide(text.begin(), text.end());
    bool narrowOk = false;
    bool wideOk = false;
    const auto narrowDouble = _ZN3WTF18charactersToDoubleEPKhmPb(
        reinterpret_cast<const unsigned char*>(text.data()), text.size(), &narrowOk);
    const auto wideDouble = _ZN3WTF18charactersToDoubleEPKDsmPb(wide.data(), wide.size(), &wideOk);
    std::size_t narrowCount = 0;
    std::size_t wideCount = 0;
    const auto narrowFloat = _ZN3WTF17charactersToFloatEPKhmRm(
        reinterpret_cast<const unsigned char*>(text.data()), text.size(), &narrowCount);
    const auto wideFloat = _ZN3WTF17charactersToFloatEPKDsmRm(wide.data(), wide.size(), &wideCount);
    std::cout << std::hex << std::bit_cast<std::uint64_t>(narrowDouble) << ' '
        << std::bit_cast<std::uint64_t>(wideDouble) << ' ' << narrowOk << ' ' << wideOk << ' '
        << std::bit_cast<std::uint32_t>(narrowFloat) << ' ' << std::bit_cast<std::uint32_t>(wideFloat) << ' '
        << narrowCount << ' ' << wideCount << '\n';
}

int main() {
    for (const auto* edge : {"-0", "1e+", "  .25\t", "0x1.8p0", "-1e999", "5e-324",
         "1.000000059604644775390625", "7.0064923216240854e-46", "1,5"}) ratio(edge);
    std::mt19937 random(413);
    for (int index = 0; index < 12000; ++index) {
        const auto n = 1 + random() % 810;
        const auto point = random() % n;
        std::string text = random() & 1 ? "+" : "-";
        for (unsigned digit = 0; digit < n; ++digit) {
            if (digit == point) text += '.';
            text += '0' + random() % 10;
        }
        text += "e" + std::to_string(static_cast<int>(random() % 2000) - 1400);
        if (index % 7 == 0) text += 'x';
        ratio(std::move(text));
    }
}
