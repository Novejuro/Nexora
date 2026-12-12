#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace Nexora::Directory {
    namespace fs = std::filesystem;

    fs::path official();
    fs::path portable();
    std::string utf8(const fs::path& path);
    std::vector<std::string> scan(const fs::path& root, std::error_code& error);
}
