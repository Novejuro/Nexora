#include "Directory.hpp"
#include "Manifest.hpp"

#include <SDL3/SDL_filesystem.h>
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <map>
#include <set>

namespace Nexora::Directory {

std::string utf8(const fs::path& path) {
    auto bytes = path.u8string();
    return {bytes.begin(), bytes.end()};
}

fs::path official() {
#ifdef _WIN32
    const auto* roaming = _wgetenv(L"APPDATA");
    if (roaming && *roaming) return fs::path(roaming) / ".minecraft";
#else
    const auto* home = std::getenv("HOME");
    if (home && *home) {
#ifdef __APPLE__
        return fs::path(home) / "Library/Application Support/minecraft";
#else
        return fs::path(home) / ".minecraft";
#endif
    }
#endif
    return {};
}

fs::path portable() {
    const char* base = SDL_GetBasePath();
    if (!base || !*base) return {};
    return fs::path(std::u8string_view(reinterpret_cast<const char8_t*>(base))) / ".minecraft";
}

namespace {

// ZIP records store little-endian integers.
unsigned number(std::string_view data, size_t offset, int count = 2) {
    unsigned n = 0;
    while (count) n = n * 256 + static_cast<unsigned char>(data[offset + --count]);
    return n;
}

bool clientJar(const fs::path& path, std::string entry) {
    std::error_code ec;
    if (!fs::is_regular_file(path, ec)) return false;
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    std::streamoff size = file.tellg();
    if (size < 22) return false;
    std::string tail(std::min<std::streamoff>(size, 65535 + 22), '\0');
    file.seekg(size - static_cast<std::streamoff>(tail.size()));
    if (!file.read(tail.data(), tail.size())) return false;
    auto end = tail.rfind("PK\005\006");
    if (end == std::string::npos || end + 22 > tail.size()
        || end + 22 + number(tail, end + 20) != tail.size()) return false;
    auto start = number(tail, end + 16, 4);
    auto length = number(tail, end + 12, 4);
    if (length > 32 * 1024 * 1024 || uint64_t(start) + length != size - tail.size() + end)
        return false;
    std::string index(length, '\0');
    file.seekg(start);
    if (!file.read(index.data(), length)) return false;
    std::replace(entry.begin(), entry.end(), '.', '/');
    entry += ".class";
    std::string_view records(index);
    while (records.size() >= 46 && records.starts_with("PK\001\002")) {
        auto name = number(records, 28);
        auto span = 46 + name + number(records, 30) + number(records, 32);
        if (span > records.size()) return false;
        if (records.substr(46, name) == entry && number(records, 24, 4) > 0) {
            file.seekg(number(records, 42, 4));
            char header[4];
            return file.read(header, 4) && std::string_view(header, 4) == "PK\003\004";
        }
        records.remove_prefix(span);
    }
    return false;
}

std::optional<Manifest> load(const fs::path& path) {
    std::error_code ec;
    if (!fs::is_regular_file(path, ec)) return {};
    auto size = fs::file_size(path, ec);
    if (ec || size > 8 * 1024 * 1024) return {};
    std::string data(size, '\0');
    std::ifstream file(path, std::ios::binary);
    if (!file.read(data.data(), size)) return {};
    return ManifestReader(data).read();
}

} // namespace

std::vector<Version> scan(const fs::path& root, std::error_code& error) {
    error.clear();
    if (root.empty() || !fs::is_directory(root, error)) {
        if (!error) error = std::make_error_code(std::errc::not_a_directory);
        return {};
    }
    const auto versions = root / "versions";
    if (!fs::exists(versions, error)) return {};
    std::map<std::string, Manifest> manifests;
    std::map<std::string, fs::path> jars;
    for (fs::directory_iterator it(versions, error), end; it != end; it.increment(error)) {
        std::error_code ec;
        if (!it->is_directory(ec)) continue;
        auto base = it->path() / it->path().filename();
        auto id = utf8(base.filename());
        auto info = load(fs::path(base) += ".json");
        if (!info || info->id != id) continue;
        jars.emplace(id, base += ".jar");
        manifests.emplace(id, std::move(*info));
    }

    std::vector<Version> found;
    std::map<std::string, bool> checked;
    for (const auto& [id, info] : manifests) {
        const Manifest* current = &info;
        int java = info.java;
        std::set<std::string> visited;
        while (!current->parent.empty() && visited.insert(current->id).second) {
            auto parent = manifests.find(current->parent);
            if (parent == manifests.end()) break;
            current = &parent->second;
            if (!java) java = current->java;
        }
        if (!current->parent.empty() || current->mainClass.empty()) continue;
        const auto& jar = info.jar.empty() ? current->id : info.jar;
        if (!jars.contains(jar)) continue;
        if (!checked.contains(jar)) {
            checked[jar] = clientJar(jars.at(jar), manifests.at(jar).mainClass);
        }
        if (checked.at(jar)) found.push_back({id, java ? java : 8});
    }
    return found;
}

} // namespace Nexora::Directory
