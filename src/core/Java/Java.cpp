#include "Java.hpp"
#include "../JsonReader.hpp"

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <set>
#include <sstream>
#ifdef _WIN32
#include <windows.h>
#endif

namespace Nexora::Java {
namespace fs = std::filesystem;

namespace {
class ConfigReader : private JsonReader {
public:
    explicit ConfigReader(std::string_view data) : JsonReader(data) {}

    bool read(Settings& settings) {
        space();
        if (!take('{')) return false;
        space();
        if (!take('}')) {
            std::set<std::string> keys;
            do {
                space();
                std::string key, value;
                if (!string(key) || !keys.insert(key).second) return false;
                space();
                if (!take(':')) return false;
                space();
                if (!string(value) || value.find('\0') != std::string::npos) return false;
                if (key == "javaExecutable") settings.executable = value;
                else if (key == "jvmArguments") settings.jvm = value;
                else if (key == "gameArguments") settings.game = value;
                else return false;
                space();
            } while (take(','));
            if (!take('}')) return false;
        }
        space();
        return input.empty();
    }
};

std::string encode(std::string_view value) {
    constexpr char hex[] = "0123456789abcdef";
    std::string out = "\"";
    for (unsigned char c : value) {
        if (c < 32) {
            out += "\\u00";
            out += hex[c >> 4];
            out += hex[c & 15];
        } else {
            if (c == '"' || c == '\\') out += '\\';
            out += static_cast<char>(c);
        }
    }
    return out + '"';
}
} // namespace

Settings Settings::read(const fs::path& file, bool& ok) {
    ok = false;
    if (file.empty()) return {};
    Settings options;
    std::error_code ec;
    if (fs::exists(file, ec)) {
        auto size = fs::file_size(file, ec);
        if (ec || size > 1024 * 1024) return {};
        std::ifstream stream(file, std::ios::binary);
        std::string data(size, '\0');
        if (!stream.read(data.data(), size) || !ConfigReader(data).read(options)) return {};
        ok = true;
        return options;
    }
    if (ec) return {};

    // Earlier builds wrote empty arguments when only the runtime was changed.
    std::ifstream legacy(file.parent_path() / "launch.conf");
    std::string executable, jvm, game;
    if (legacy >> std::quoted(executable) >> std::quoted(jvm) >> std::quoted(game)) {
        options.executable = executable;
        if (!jvm.empty()) options.jvm = jvm;
        if (!game.empty()) options.game = game;
    }
    ok = options.save(file);
    return options;
}

bool Settings::save(const fs::path& file) const {
    if (file.empty()) return false;
    auto temp = file;
    temp += ".tmp";
    std::ofstream stream(temp, std::ios::binary);
    stream << "{\n  \"javaExecutable\": " << encode(executable)
           << ",\n  \"jvmArguments\": " << encode(jvm)
           << ",\n  \"gameArguments\": " << encode(game) << "\n}\n";
    stream.close();
    if (!stream) return false;
    std::error_code ec;
    fs::rename(temp, file, ec);
    return !ec;
}

namespace {
#ifdef _WIN32
constexpr auto binary = "java.exe";
constexpr auto separator = L';';
#else
constexpr auto binary = "java";
constexpr auto separator = ':';
#endif

// Read the JDK/JRE release file without running executables found on PATH.
void inspect(fs::path path, std::set<fs::path>& seen, std::vector<Runtime>& result) {
    std::error_code ec;
    if (!path.is_absolute()) return;
    if (fs::is_directory(path, ec)) path /= fs::path("bin") / binary;
    if (path.filename() != binary || !fs::is_regular_file(path, ec)) return;
    path = fs::canonical(path, ec);
    if (ec || !seen.insert(path).second) return;
#ifndef _WIN32
    using P = fs::perms;
    if ((fs::status(path, ec).permissions() & (P::owner_exec | P::group_exec | P::others_exec))
        == P::none || ec) return;
#endif
    auto home = path.parent_path().parent_path();
    auto release = home / "release";
    if (!fs::is_regular_file(release, ec) && home.filename() == "jre")
        release = home.parent_path() / "release";
    if (!fs::is_regular_file(release, ec) || fs::file_size(release, ec) > 65536) return;
    std::ifstream in(release);
    for (std::string line; std::getline(in, line);) {
        if (!line.starts_with("JAVA_VERSION=")) continue;
        std::string version;
        std::istringstream value(line.substr(13));
        if (!(value >> std::quoted(version)) || version.empty()) return;
        std::string_view digits(version);
        if (digits.starts_with("1.")) digits.remove_prefix(2);
        int major = 0;
        auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), major);
        if (error == std::errc{} && major > 0 &&
            (end == digits.data() + digits.size() || *end == '.' || *end == '-' || *end == '+'))
            result.push_back({path, version, major});
        return;
    }
}
} // namespace

std::vector<Runtime> discover(const fs::path& manual) {
    std::set<fs::path> seen;
    std::vector<Runtime> result;
    auto add = [&](const fs::path& path) { inspect(path, seen, result); };
    auto search = [&](const fs::path& root) {
        std::error_code ec;
        for (fs::directory_iterator it(root, ec), end; it != end; it.increment(ec)) {
#ifdef __APPLE__
            add(it->path() / "Contents/Home");
#else
            add(it->path());
#endif
        }
    };
#ifdef _WIN32
    if (auto home = _wgetenv(L"JAVA_HOME")) add(home);
    auto paths = _wgetenv(L"PATH");
    for (auto product : {L"JDK", L"JRE", L"Java Development Kit", L"Java Runtime Environment"}) {
        const auto key = std::wstring(L"SOFTWARE\\JavaSoft\\") + product;
        HKEY versions;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, key.c_str(), 0, KEY_READ, &versions) != ERROR_SUCCESS)
            continue;
        for (DWORD i = 0; ; ++i) {
            wchar_t version[256];
            DWORD count = 256;
            if (RegEnumKeyExW(versions, i, version, &count, nullptr, nullptr, nullptr, nullptr)
                != ERROR_SUCCESS) break;
            wchar_t home[4096];
            DWORD bytes = sizeof(home);
            if (RegGetValueW(versions, version, L"JavaHome", RRF_RT_REG_SZ, nullptr, home, &bytes)
                == ERROR_SUCCESS) add(home);
        }
        RegCloseKey(versions);
    }
    if (auto base = _wgetenv(L"ProgramFiles")) {
        for (auto vendor : {"Java", "Eclipse Adoptium", "Microsoft", "Amazon Corretto", "Zulu"})
            search(fs::path(base) / vendor);
    }
    if (auto user = _wgetenv(L"USERPROFILE")) search(fs::path(user) / ".jdks");
#else
    if (auto home = std::getenv("JAVA_HOME")) add(home);
    auto paths = std::getenv("PATH");
#ifdef __APPLE__
    search("/Library/Java/JavaVirtualMachines");
    if (auto user = std::getenv("HOME")) search(fs::path(user) / "Library/Java/JavaVirtualMachines");
#else
    search("/usr/lib/jvm");
    search("/usr/local/lib/jvm");
#endif
#endif
    if (paths) {
        std::basic_istringstream<fs::path::value_type> dirs(paths);
        for (fs::path::string_type dir; std::getline(dirs, dir, separator);)
            add(fs::path(dir) / binary);
    }
    add(manual);
    std::stable_sort(result.begin(), result.end(), [](const Runtime& a, const Runtime& b) {
        return a.major > b.major;
    });
    return result;
}

const Runtime* resolve(const std::vector<Runtime>& available, int required, const fs::path& manual) {
    std::error_code ec;
    for (const auto& runtime : available) {
        if (manual.empty() ? (!required || runtime.major == required)
                           : fs::equivalent(runtime.executable, manual, ec)) return &runtime;
    }
    return nullptr;
}
} // namespace Nexora::Java
