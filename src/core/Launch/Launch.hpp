#pragma once

#include "../Directory/Directory.hpp"
#include "../Java/Java.hpp"
#include "Dependencies.hpp"

namespace Nexora::Launch {
std::vector<std::string> prepare(const std::filesystem::path& root,
    const Directory::Version& game, const Java::Runtime& java, const Java::Settings& options,
    Progress progress = {});
}
