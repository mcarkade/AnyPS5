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

std::wstring CurrentDirectory() {
    std::wstring result(32768, L'\0');
    const DWORD count = GetCurrentDirectoryW(static_cast<DWORD>(result.size()), result.data());
    Require(count != 0 && count < result.size(), "read the current directory");
    result.resize(count);
    return result;
}

std::filesystem::path Verbatim(const std::filesystem::path& path) {
    std::filesystem::path result(L"\\\\?\\");
    result += path.native();
    return result;
}

struct Fixture {
    const std::filesystem::path original = std::filesystem::current_path();
    const std::filesystem::path root = std::filesystem::temp_directory_path() /
        ("anyps5-autorun-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));

    ~Fixture() {
        SetCurrentDirectoryW(original.c_str());
        std::cout << "Fixture retained in disposable runner temp: " << root.string() << std::endl;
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
            int token = 99;
            return sentinel >> token ? token : 99;
        }

        Fixture fixture;
        Require(std::filesystem::create_directory(fixture.root), "create the fixture directory");
        const auto child = fixture.root / "autorun-fixture-child.exe";
        Require(std::filesystem::copy_file(self, child), "copy the native child fixture");
        const auto writeToken = [](const std::filesystem::path& directory, int value) {
            std::ofstream token(directory / "autorun-directory-token.txt");
            token << value << '\n';
            Require(token.good(), "write the current-directory token");
        };

        _putenv_s("ANYPS5_AUTORUN_NO_PAUSE", "1");
        writeToken(fixture.root, 41);
        Require(SetCurrentDirectoryW(fixture.root.c_str()) != FALSE, "enter the short fixture directory");
        Require(Cli::Autorun(Io::Utf8Path(child), true) == 41, "launch from a short directory with inherited files");

        auto deep = fixture.root;
        while (deep.native().size() <= MAX_PATH + 4) {
            deep /= L"autorun-long-directory-component-with-ordinary-name";
            Require(CreateDirectoryW(Verbatim(deep).c_str(), nullptr) != FALSE, "create an NTFS path component");
        }
        const auto verbatim = Verbatim(deep);
        writeToken(verbatim, 42);

        std::wstring alias(32768, L'\0');
        length = GetShortPathNameW(verbatim.c_str(), alias.data(), static_cast<DWORD>(alias.size()));
        Require(length != 0 && length < alias.size(), "get the fixture's NTFS short alias");
        alias.resize(length);
        if (alias.starts_with(L"\\\\?\\")) alias.erase(0, 4);
        Require(alias.size() < MAX_PATH - 1, "the hosted NTFS fixture did not provide a short enough 8.3 alias");
        Require(std::filesystem::equivalent(verbatim, alias), "verify the alias identifies the same directory");
        Require(SetCurrentDirectoryW(deep.c_str()) != FALSE, "enter the long, unprefixed directory");
        const auto before = CurrentDirectory();
        Require(before.size() > MAX_PATH - 2, "verify that the relinker sees a long current directory");
        std::cout << "Fixture volume: " << fixture.root.root_path().string() << std::endl;
        std::cout << "Long current directory length " << before.size() << "; short alias length " << alias.size() << std::endl;

        if (argc == 2 && std::string(argv[1]) == "baseline") {
            try {
                Cli::Autorun(Io::Utf8Path(child), true);
            } catch (const Domain::RelinkerException& error) {
                Require(std::string(error.what()).ends_with(" (error 87)"), "baseline produced an unexpected launch error");
                std::cout << "Baseline reproduced " << error.what() << std::endl;
                return 0;
            }
            throw std::runtime_error("Baseline unexpectedly launched from the long directory");
        }
        Require(Cli::Autorun(Io::Utf8Path(child), true) == 42, "launch from the long directory and read its relative token");
        Require(CurrentDirectory() == before, "the parent current directory changed");
        std::cout << "Candidate kept the parent's directory and the child read the same-directory token.\n";

        auto tooLong = fixture.root;
        for (int i = 0; i < 38; ++i) {
            tooLong /= L"cwdprobe";
            Require(CreateDirectoryW(Verbatim(tooLong).c_str(), nullptr) != FALSE, "create a path with no short enough alias");
        }
        Require(SetCurrentDirectoryW(tooLong.c_str()) != FALSE, "enter the directory with no short enough alias");
        const auto unavailable = CurrentDirectory();
        try {
            Cli::Autorun(Io::Utf8Path(child), true);
        } catch (const std::exception& error) {
            const std::string message = error.what();
            Require(message.starts_with("Autorun: the launch directory is longer") ||
                message.starts_with("Autorun: GetShortPathNameW of the launch directory"),
                "the unavailable alias produced an unrelated exception");
            Require(CurrentDirectory() == unavailable, "the failed launch changed the parent directory");
            std::cout << "Candidate reported the unavailable short alias: " << message << '\n';
            return 0;
        }
        throw std::runtime_error("Candidate launched without a short enough directory alias");
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}