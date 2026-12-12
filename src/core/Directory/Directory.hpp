#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace Nexora::Directory {
    namespace fs = std::filesystem;

    fs::path official();
    fs::path portable();
    std::string utf8(const fs::path& path);
    struct Version {
        std::string id;
        int java;
    };
    std::vector<Version> scan(const fs::path& root, std::error_code& error);
}
