
#include <array>
#include <cfenv>
#include <clocale>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>

#include "UpscaleMode.hpp"
#include "video-parsers.inc"
#include "CharactersToNumber.cpp"

static int checks = 0;
#define CHECK(condition) do { ++checks; if (!(condition)) throw std::runtime_error(#condition); } while (false)

template<class Call>
static void reject(Call call) {
    bool threw = false;
    try { call(); }
    catch (const std::runtime_error&) { threw = true; }
    CHECK(threw);
}

static float agc(const char* text) { return AgcDriver::SelectUpscaleMode("fsr", text).sharpness; }
static double axis(std::string_view text) { return parseNumber(std::string(text), "mouse vertical scale", 0.1, 10.0); }
static double deadzone(std::string_view text) { return parseNumber(std::string(text), "mouse deadzone offset", 0.0, 0.9); }

static void caller_checks() {
    CHECK(AgcDriver::SelectUpscaleMode(nullptr, nullptr).sharpness == 0.2f);
    CHECK(agc(".5") == 0.5f && agc("1.e+0") == 1.0f);
    CHECK(agc("-0") == 0.0f && std::signbit(agc("-0")));
    CHECK(agc("7.0064923216240854e-46") == std::numeric_limits<float>::denorm_min());
    CHECK(agc("1.0000000596046447755") == std::nextafter(1.f,2.f));
    CHECK(agc("1.000000059604644775390625") == 1.f);
    CHECK(agc("2.00000001") == 2.f);
    for (const char* text : {"7.006492321624085e-46","1e-999","2.0000002","-1e-45","1e99","inf","nan"," 1.5","+1.5","0x1.8p0","1,5","1e","1.5x"}) {
        reject([text]{ (void)agc(text); });
    }
    CHECK(parseMouseSensitivity("5e-324") == std::numeric_limits<double>::denorm_min());
    CHECK(parseMouseSensitivity("10.0000000000000001") == 10.0);
    CHECK(axis("1e-1")==0.1 && axis("10")==10.0);
    CHECK(deadzone("-0") == 0.0 && std::signbit(deadzone("-0")));
    CHECK(deadzone("5e-324") == std::numeric_limits<double>::denorm_min());
    for (const char* text : {"-0","2e-324","inf","nan","0x1.8p0","+1"," 1","1,5","1e","10.000000000000002"}) {
        reject([text]{ (void)parseMouseSensitivity(text); });
    }
    for (const char* text : {"0.0999","0.00001","-0","5e-324","10.000000000000002","1e309"}) {
        reject([text]{ (void)axis(text); });
    }
    const auto converter_float = [](std::string_view text, std::size_t& read) {
        return _ZN3WTF17double_conversion23StringToDoubleConverter13StringToFloatEPKcmPm(text.data(), text.size(), &read);
    };
    const auto converter_double = [](std::string_view text, std::size_t& read) {
        return _ZN3WTF17double_conversion23StringToDoubleConverter14StringToDoubleEPKcmPm(text.data(), text.size(), &read);
    };
    std::size_t read=0;
    CHECK(converter_float("1.0000000596046447755",read)==std::nextafter(1.f,2.f) && read==21);
    CHECK(converter_float("1.000000059604644775390625",read)==1.f && read==26);
    CHECK(converter_float("7.0064923216240854e-46",read)==std::numeric_limits<float>::denorm_min() && read==22);
    CHECK(converter_float("7.006492321624085e-46",read)==0.f && read==21);
    CHECK(converter_float("1e999999",read)==std::numeric_limits<float>::infinity() && read==8);
    const double under=converter_double("-1e-1000",read);
    CHECK(under==0.0 && std::signbit(under) && read==8);
    CHECK(converter_double("4.9406564584124654e-324",read)==std::numeric_limits<double>::denorm_min() && read==23);
    CHECK(converter_double("1e+x",read)==1.0 && read==1);
    CHECK(converter_double("0x10",read)==0.0 && read==1);
    CHECK(converter_double("1,5",read)==1.0 && read==1);
    CHECK(converter_double("+1.25",read)==1.25 && read==5);
    CHECK(converter_double(" 1",read)==0.0 && read==0);
    bool ok=false;
    const std::string halfway="1.0000000596046447755";
    CHECK(_ZN3WTF17charactersToFloatEPKhmPb(reinterpret_cast<const unsigned char*>(halfway.data()),halfway.size(),&ok)==1.f && ok);
}

int main() {
    caller_checks();
    const auto* locale = std::setlocale(LC_NUMERIC, "de_DE.UTF-8");
    CHECK(locale!=nullptr && std::strcmp(std::localeconv()->decimal_point,",")==0);
    caller_checks();
    CHECK(std::strcmp(std::localeconv()->decimal_point,",")==0);
    std::cout << checks << " baseline caller checks passed in C and " << locale << '\n';
}
