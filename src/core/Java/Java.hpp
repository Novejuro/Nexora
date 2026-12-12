#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace Nexora::Java {
struct Runtime {
    std::filesystem::path executable;
    std::string version;
    int major;
};

struct Settings {
    std::string executable, jvm, game;
    static Settings read(const std::filesystem::path& file);
    bool save(const std::filesystem::path& file) const;
};

std::vector<Runtime> discover(const std::filesystem::path& manual);
const Runtime* resolve(const std::vector<Runtime>& available, int required,
                       const std::filesystem::path& manual);
}
