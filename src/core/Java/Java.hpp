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
    std::string executable;
    std::string jvm = "-Xmx4G -XX:+UseG1GC";
    std::string game = "--width 1280 --height 720";
    static Settings read(const std::filesystem::path& file, bool& ok);
    bool save(const std::filesystem::path& file) const;
};

std::vector<Runtime> discover(const std::filesystem::path& manual);
const Runtime* resolve(const std::vector<Runtime>& available, int required,
                       const std::filesystem::path& manual);
}
