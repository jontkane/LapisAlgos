#pragma once
#include "test_pch.hpp"
#include "../Diagnostics.hpp"
#include <chrono>
#include <filesystem>
#include <iostream>
#include <syncstream>

namespace lapis::test {
    // Separate temp directory for each test; never modify the distributed fixtures.
    class TempDirectory {
    public:
        TempDirectory() {
            const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
            for (unsigned i = 0; ; ++i) {
                _path = std::filesystem::temp_directory_path() /
                    ("lapisalgos-test-" + std::to_string(stamp) + "-" + std::to_string(i));
                if (std::filesystem::create_directory(_path)) {
                    break;
                }
            }
        }
        ~TempDirectory() {
            std::error_code ec;
            std::filesystem::remove_all(_path, ec);
        }
        TempDirectory(const TempDirectory&) = delete;
        TempDirectory& operator=(const TempDirectory&) = delete;
        std::filesystem::path file(const char* name) const { return _path / name; }
    private:
        std::filesystem::path _path;
    };

    // The public API has no getter/reset operation. Restore the default behavior
    // explicitly, even if a fatal assertion exits a test early.
    class DiagnosticCapture {
    public:
        DiagnosticCapture() {
            setLapisAlgosDiagnosticCallback([this](DiagnosticLevel level, std::string_view message) {
                messages.emplace_back(level, std::string(message));
            });
        }
        ~DiagnosticCapture() {
            setLapisAlgosDiagnosticCallback([](DiagnosticLevel level, std::string_view msg) {
                std::osyncstream(std::cerr) << "lapisalgos "
                    << (level == DiagnosticLevel::Error ? "error: " : "warning: ") << msg << '\n';
            });
        }
        DiagnosticCapture(const DiagnosticCapture&) = delete;
        DiagnosticCapture& operator=(const DiagnosticCapture&) = delete;
        std::vector<std::pair<DiagnosticLevel, std::string>> messages;
    };
}
