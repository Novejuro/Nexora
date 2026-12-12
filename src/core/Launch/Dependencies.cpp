#include "Dependencies.hpp"
#include "../Directory/Directory.hpp"

#include "../Download/Download.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <fstream>
#include <random>
#include <stdexcept>


namespace Nexora::Launch {
namespace fs = std::filesystem;
namespace {
using std::runtime_error;

// SHA-1 is the checksum format used in Mojang's version and asset manifests.
std::string checksum(const fs::path& file) {
    std::ifstream input(file, std::ios::binary);
    if (!input) return {};
    std::array<uint32_t, 5> state{0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0};
    std::array<unsigned char, 64> block{};
    auto transform = [&] {
        uint32_t w[80]{};
        for (int i = 0; i < 64; ++i) w[i / 4] = (w[i / 4] << 8) | block[i];
        for (int i = 16; i < 80; ++i)
            w[i] = std::rotl(w[i-3] ^ w[i-8] ^ w[i-14] ^ w[i-16], 1);
        auto [a,b,c,d,e] = state;
        for (int i = 0; i < 80; ++i) {
            uint32_t f;
            if (i < 20) f = ((b & c) | (~b & d)) + 0x5a827999u;
            else if (i < 40) f = (b ^ c ^ d) + 0x6ed9eba1u;
            else if (i < 60) f = ((b & c) | (b & d) | (c & d)) + 0x8f1bbcdcu;
            else f = (b ^ c ^ d) + 0xca62c1d6u;
            auto next = std::rotl(a, 5) + f + e + w[i];
            e = d;
            d = c;
            c = std::rotl(b, 30);
            b = a;
            a = next;
        }
        state[0] += a;
        state[1] += b;
        state[2] += c;
        state[3] += d;
        state[4] += e;
    };
    uint64_t bits = 0;
    while (input.read(reinterpret_cast<char*>(block.data()), 64)) {
        transform();
        bits += 512;
    }
    if (!input.eof()) return {};
    auto used = input.gcount();
    bits += used * 8;
    block[used++] = 0x80;
    std::fill(block.begin() + used, block.end(), 0);
    if (used > 56) {
        transform();
        block.fill(0);
    }
    for (int i = 0; i < 8; ++i) block[63-i] = static_cast<unsigned char>(bits >> (8*i));
    transform();
    std::string hex;
    for (auto n : state)
        for (int shift = 28; shift >= 0; shift -= 4)
            hex += "0123456789abcdef"[(n >> shift) & 15];
    return hex;
}

void verifyHash(const std::string& hash) {
    if (hash.size() != 40 || hash.find_first_not_of("0123456789abcdef") != std::string::npos)
        throw runtime_error("Invalid dependency checksum.");
}

void fetch(const fs::path& root, const fs::path& relative, const std::string& hash,
           const std::string& url, const std::string& label, Progress& progress) {
    if (progress.stop.stop_requested()) throw runtime_error("Preparation canceled.");
    progress.update("Checking " + label);
    verifyHash(hash);
    if (relative.empty() || relative.has_root_path()) throw runtime_error("Invalid dependency path.");
    auto target = fs::canonical(root);
    for (const auto& name : relative) {
        if (name.empty() || name == "." || name == ".." || name.string().find(':') != std::string::npos)
            throw runtime_error("Invalid dependency path.");
        target /= name;
        if (fs::is_symlink(target)) throw runtime_error("Linked dependency path is unsupported.");
    }
    if (fs::is_regular_file(target) && checksum(target) == hash) return;
    fs::create_directories(target.parent_path());
    auto temp = target;
    temp += "." + std::to_string(std::random_device{}()) + ".part";
    struct Cleanup {
        fs::path path;
        ~Cleanup() { std::error_code ec; fs::remove(path, ec); }
    } cleanup{temp};
    progress.update("Downloading " + label);
    Download::receive(url, temp, progress.stop);
    auto name = Directory::utf8(target.filename());
    if (checksum(temp) != hash) throw runtime_error("Checksum mismatch: " + name);
    fs::rename(temp, target);
}
} // namespace

void ensureLibrary(const fs::path& root, const JsonValue& artifact, Progress& progress) {
    const auto& path = artifact["path"].text;
    if (!path.ends_with(".jar") || path.find_first_not_of(
            "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_./+-") != std::string::npos)
        throw runtime_error("Unsupported library path.");
    fetch(root, fs::path("libraries") / path, artifact["sha1"].text,
          "https://libraries.minecraft.net/" + path, Directory::utf8(fs::path(path).filename()), progress);
    ++progress.done;
}

void ensureAssets(const fs::path& root, const JsonValue& index, Progress& progress) {
    auto id = index["id"].text;
    if (id.empty() || id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-")
                      != std::string::npos) throw runtime_error("Invalid asset index.");
    auto hash = index["sha1"].text;
    auto path = fs::path("assets/indexes") / (id + ".json");
    fetch(root, path, hash, "https://piston-meta.mojang.com/v1/packages/" + hash + "/" + id + ".json", id + ".json", progress);
    auto size = fs::file_size(root / path);
    if (size > 16777216) throw runtime_error("Asset index too large.");
    std::string data(size, '\0');
    std::ifstream file(root / path, std::ios::binary);
    if (!file.read(data.data(), size)) throw runtime_error("Cannot read asset index.");
    auto doc = ManifestReader(data).document();
    if (!doc || (*doc)["objects"].fields.empty()) throw runtime_error("Invalid asset index.");
    progress.done = 0;
    progress.total = (*doc)["objects"].fields.size();
    for (const auto& [name, object] : (*doc)["objects"].fields) {
        const auto& digest = object["hash"].text;
        verifyHash(digest);
        auto key = digest.substr(0, 2) + "/" + digest;
        fetch(root, fs::path("assets/objects") / key, digest,
              "https://resources.download.minecraft.net/" + key, name, progress);
        ++progress.done;
    }
}
} // namespace Nexora::Launch
