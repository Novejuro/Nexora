#pragma once

#include <filesystem>
#include <stop_token>
#include <string>

namespace Nexora::Download {
// Called on a worker thread. The caller verifies and publishes the temporary file.
void receive(const std::string& url, const std::filesystem::path& temp, std::stop_token stop);
}
