#pragma once

#include "../Directory/Manifest.hpp"
#include <filesystem>
#include <stop_token>
#include <functional>

namespace Nexora::Launch {
struct Progress {
    std::stop_token stop;
    std::function<void(float, std::string)> report;
    size_t done = 0;
    size_t total = 0;
    void update(const std::string& text) const {
        if (report) report(total ? float(done) / total : -1.f, text);
    }
};
void ensureAssets(const std::filesystem::path& root, const JsonValue& index, Progress& progress);
void ensureLibrary(const std::filesystem::path& root, const JsonValue& artifact, Progress& progress);
}
