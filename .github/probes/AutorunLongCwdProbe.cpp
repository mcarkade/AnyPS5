#include <Cli.hpp>
#include <domain/Types.hpp>
#include <io/NativePath.hpp>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <windows.h>

namespace {

void Require(bool value, const char* stage) {
    if (!value) throw std::runtime_error(std::string(stage) + " (Win32 " + std::to_string(GetLastError()) + ")");
}

struct Fixture {
    const std::filesystem::path original = std::filesystem::current_path();
    const std::filesystem::path root = std::filesystem::temp_directory_path() /
        ("anyps5-autorun-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));

    ~Fixture() {
        SetCurrentDirectoryW(original.c_str());
        std::error_code error;
        std::filesystem::remove_all(std::filesystem::path(L"\\\\?\\") += root.native(), error);
    }
};

}

int main(int argc, const char* const* argv) {
    try {
        std::wstring self(32768, L'\0');
        DWORD length = GetModuleFileNameW(nullptr, self.data(), static_cast<DWORD>(self.size()));
        Require(length != 0 && length < self.size(), "locate the probe executable");
        self.resize(length);
        if (std::filesystem::path(self).filename() == L"autorun-fixture-child.exe") {
            std::ifstream sentinel("autorun-directory-token.txt");
            std::string token;
            sentinel >> token;
            return token == "same-directory" ? 42 : 99;
        }

        Fixture fixture;
        Require(std::filesystem::create_directory(fixture.root), "create the fixture directory");
        const auto child = fixture.root / "autorun-fixture-child.exe";
        Require(std::filesystem::copy_file(self, child), "copy the native child fixture");
        const auto writeToken = [](const std::filesystem::path& directory) {
            std::ofstream token(directory / "autorun-directory-token.txt");
            token << "same-directory\n";
            Require(token.good(), "write the current-directory token");
        };

        _putenv_s("ANYPS5_AUTORUN_NO_PAUSE", "1");
        writeToken(fixture.root);
        Require(SetCurrentDirectoryW(fixture.root.c_str()) != FALSE, "enter the short fixture directory");
        Require(Cli::Autorun(Io::Utf8Path(child), true) == 42, "launch from a short directory with inherited files");

        auto deep = fixture.root;
        while (deep.native().size() <= MAX_PATH + 4) {
            deep /= L"autorun-long-directory-component-with-ordinary-name";
            auto verbatim = std::filesystem::path(L"\\\\?\\");
            verbatim += deep.native();
            Require(CreateDirectoryW(verbatim.c_str(), nullptr) != FALSE, "create an NTFS path component");
        }
        auto verbatim = std::filesystem::path(L"\\\\?\\");
        verbatim += deep.native();
        writeToken(verbatim);

        std::wstring alias(32768, L'\0');
        length = GetShortPathNameW(verbatim.c_str(), alias.data(), static_cast<DWORD>(alias.size()));
        Require(length != 0 && length < alias.size(), "get the fixture's NTFS short alias");
        alias.resize(length);
        if (alias.starts_with(L"\\\\?\\")) alias.erase(0, 4);
        Require(alias.size() < MAX_PATH - 1, "the hosted NTFS fixture did not provide a short enough 8.3 alias");
        Require(std::filesystem::equivalent(verbatim, alias), "verify the alias identifies the same directory");
        Require(SetCurrentDirectoryW(deep.c_str()) != FALSE, "enter the long, unprefixed directory");
        const DWORD required = GetCurrentDirectoryW(0, nullptr);
        Require(required > MAX_PATH - 1, "verify that the relinker sees a long current directory");
        std::cout << "Long current directory length " << required - 1 << "; short alias length " << alias.size() << '\n';

        if (argc == 2 && std::string(argv[1]) == "baseline") {
            try {
                Cli::Autorun(Io::Utf8Path(child), true);
            } catch (const Domain::RelinkerException& error) {
                Require(std::string(error.what()).ends_with(" (error 87)"), "baseline produced an unexpected launch error");
                std::cout << "Baseline reproduced " << error.what() << '\n';
                return 0;
            }
            throw std::runtime_error("Baseline unexpectedly launched from the long directory");
        }
        Require(Cli::Autorun(Io::Utf8Path(child), true) == 42, "launch from the long directory and read its relative token");
        Require(GetCurrentDirectoryW(0, nullptr) == required, "the parent current directory changed");
        std::cout << "Candidate kept the parent's directory and the child read the same-directory token.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}