#include "Launch.hpp"
#include "Dependencies.hpp"
#include "../Directory/Manifest.hpp"

#include <algorithm>
#include <fstream>
#include <stdexcept>

namespace Nexora::Launch {
namespace fs = std::filesystem;
using Directory::utf8;
using Args = std::vector<std::string>;
using std::runtime_error;

namespace {
#ifdef _WIN32
constexpr auto platform = "windows";
constexpr char separator = ';';
#elif defined(__APPLE__)
constexpr auto platform = "osx";
constexpr char separator = ':';
#else
constexpr auto platform = "linux";
constexpr char separator = ':';
#endif

void requireFile(const fs::path& path) {
    if (!fs::is_regular_file(path) || !fs::file_size(path))
        throw runtime_error("Missing file: " + utf8(path.filename()));
}

bool allowed(const JsonValue& item) {
    if (!item.fields.contains("rules")) return true;
    bool include = false;
    for (const auto& rule : item["rules"].items) {
        const auto& os = rule["os"];
        if (!os["name"].text.empty() && os["name"].text != platform) continue;
        if (os.fields.contains("version") || os.fields.contains("versionRange")) continue;
        auto arch = os["arch"].text;
        if (!arch.empty() && !(arch == "x86" && sizeof(void*) == 4)) continue;
        bool matches = true;
        for (const auto& [feature, value] : rule["features"].fields)
            if (value.text == "true") matches = false;
        if (matches) include = rule["action"].text == "allow";
    }
    return include;
}

void custom(Args& args, const std::string& line) {
    std::string word;
    bool quoted = false, started = false;
    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (!quoted && (c == ' ' || c == '\t')) {
            if (started) args.push_back(word);
            word.clear();
            started = false;
            continue;
        }
        started = true;
        if (c == '"') quoted = !quoted;
        else if (c == '\\' && i + 1 < line.size() && line[i + 1] == '"') word += line[++i];
        else word += c;
    }
    if (quoted) throw runtime_error("Unclosed quote in launch arguments.");
    if (started) args.push_back(word);
}

void expand(Args& args, const JsonValue& array, const std::map<std::string, std::string>& vars) {
    auto append = [&](std::string arg) {
        size_t pos = 0;
        while ((pos = arg.find("$" "{", pos)) != std::string::npos) {
            auto end = arg.find('}', pos);
            auto it = vars.find(arg.substr(pos + 2, end - pos - 2));
            if (end == std::string::npos || it == vars.end())
                throw runtime_error("Unsupported launch placeholder: " + arg);
            arg.replace(pos, end + 1 - pos, it->second);
            pos += it->second.size();
        }
        args.push_back(std::move(arg));
    };
    for (const auto& entry : array.items) {
        if (!allowed(entry)) continue;
        const auto& value = entry.fields.empty() ? entry : entry["value"];
        if (value.items.empty()) append(value.text);
        else for (const auto& part : value.items) append(part.text);
    }
}
} // namespace

Args prepare(const fs::path& root, const Directory::Version& game,
             const Java::Runtime& java, const Java::Settings& options, Progress progress) {
    if (java.major != game.java)
        throw runtime_error("Select Java " + std::to_string(game.java) + " in Settings.");
    requireFile(java.executable);
    auto base = root / "versions" / game.id / game.id;
    auto json = fs::path(base) += ".json";
    requireFile(json);
    auto size = fs::file_size(json);
    if (size > 8388608) throw runtime_error("Version manifest too large.");
    std::ifstream stream(json, std::ios::binary);
    std::string data(size, '\0');
    if (!stream.read(data.data(), size)) throw runtime_error("Cannot read version manifest.");
    auto doc = ManifestReader(data).document();
    if (!doc) throw runtime_error("Invalid version manifest.");
    const auto& m = *doc;
    const auto& arguments = m["arguments"];
    if (m["id"].text != game.id || m["mainClass"].text != "net.minecraft.client.main.Main"
        || m.fields.contains("inheritsFrom") || arguments["game"].items.empty()
        || arguments["jvm"].items.empty() || m["libraries"].items.empty())
        throw runtime_error("Select a modern vanilla installation.");
    auto index = m["assetIndex"]["id"].text;
    if (index.empty() || index.find_first_of("/\\:") != std::string::npos)
        throw runtime_error("Invalid asset index.");
    progress.total = std::count_if(m["libraries"].items.begin(), m["libraries"].items.end(), allowed);
    std::string cp;
    for (const auto& lib : m["libraries"].items) {
        if (!allowed(lib)) continue;
        if (lib.fields.contains("natives"))
            throw runtime_error("This version requires legacy native extraction.");
        fs::path rel(lib["downloads"]["artifact"]["path"].text);
        if (rel.empty() || rel.has_root_path() || std::find(rel.begin(), rel.end(), "..") != rel.end())
            throw runtime_error("Invalid library path.");
        auto path = root / "libraries" / rel;
        ensureLibrary(root, lib["downloads"]["artifact"], progress);
        cp += utf8(path) + separator;
    }
    auto jar = fs::path(base) += ".jar";
    requireFile(jar);
    progress.total = 0;
    ensureAssets(root, m["assetIndex"], progress);
    progress.update("Preparing Java");
    cp += utf8(jar);
    auto natives = root / "versions" / game.id / "nexora-natives";
    std::map<std::string, std::string> vars{
        {"classpath", cp}, {"classpath_separator", std::string(1, separator)},
        {"library_directory", utf8(root / "libraries")}, {"natives_directory", utf8(natives)},
        {"launcher_name", "Nexora"}, {"launcher_version", "0.1.0"},
        {"version_name", game.id}, {"version_type", m["type"].text},
        {"game_directory", utf8(root)}, {"assets_root", utf8(root / "assets")},
        {"assets_index_name", index}, {"auth_player_name", "Player"},
        {"auth_uuid", "00000000000000000000000000000000"}, {"user_type", "legacy"},
        {"auth_access_token", "0"}, {"clientid", "0"}, {"auth_xuid", "0"},
        {"user_properties", "{}"}
    };
    Args args{utf8(java.executable)};
    custom(args, options.jvm);
    expand(args, arguments["jvm"], vars);
    args.push_back(m["mainClass"].text);
    expand(args, arguments["game"], vars);
    custom(args, options.game);
    args.push_back("--demo");
    return args;
}
} // namespace Nexora::Launch
