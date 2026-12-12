#pragma once

#include <optional>
#include <charconv>
#include <string>
#include <string_view>

namespace Nexora {

struct Manifest {
    int java = 0;
    std::string id, parent, jar, mainClass;
};

// Validate the entire document, retaining only top-level launch fields.
class ManifestReader {
    std::string_view input;
    Manifest result;

    char peek() const { return input.empty() ? '\0' : input.front(); }

    bool take(char c) {
        if (input.empty() || peek() != c) return false;
        input.remove_prefix(1);
        return true;
    }

    void space() {
        while (take(' ') || take('\n') || take('\r') || take('\t')) {}
    }

    unsigned hex() {
        unsigned code = 0;
        for (int i = 0; i < 4; ++i) {
            char c = peek();
            code *= 16;
            if (c >= '0' && c <= '9') code += c - '0';
            else if (c >= 'a' && c <= 'f') code += c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') code += c - 'A' + 10;
            else return 0x110000;
            input.remove_prefix(1);
        }
        return code;
    }

    bool unicode(std::string& out) {
        unsigned code = hex();
        if (code >= 0xd800 && code <= 0xdbff) {
            if (!take('\\') || !take('u')) return false;
            unsigned low = hex();
            if (low < 0xdc00 || low > 0xdfff) return false;
            code = 0x10000 + (code - 0xd800) * 1024 + low - 0xdc00;
        }
        if (code > 0x10ffff || (code >= 0xdc00 && code <= 0xdfff)) return false;
        if (code < 128) {
            out += static_cast<char>(code);
            return true;
        }
        int shift = code < 2048 ? 6 : code < 65536 ? 12 : 18;
        unsigned lead = shift == 6 ? 0xc0 : shift == 12 ? 0xe0 : 0xf0;
        out += static_cast<char>(lead | (code >> shift));
        while (shift > 0) {
            shift -= 6;
            out += static_cast<char>(0x80 | ((code >> shift) & 63));
        }
        return true;
    }

    bool string(std::string& out) {
        if (!take('"')) return false;
        while (!take('"')) {
            if (static_cast<unsigned char>(peek()) < 32) return false;
            if (!take('\\')) {
                out += peek();
                input.remove_prefix(1);
            } else if (take('u')) {
                if (!unicode(out)) return false;
            } else {
                auto index = std::string_view("\"\\/bfnrt").find(peek());
                if (index == std::string_view::npos) return false;
                out += "\"\\/\b\f\n\r\t"[index];
                input.remove_prefix(1);
            }
        }
        return true;
    }

    bool digits() {
        auto size = input.size();
        while (peek() >= '0' && peek() <= '9') input.remove_prefix(1);
        return size != input.size();
    }

    bool value(int depth) {
        if (depth > 64) return false;
        space();
        if (peek() == '{') return object(depth);
        if (take('[')) {
            space();
            if (take(']')) return true;
            do {
                if (!value(depth + 1)) return false;
                space();
            } while (take(','));
            return take(']');
        }
        if (peek() == '"') {
            std::string ignored;
            return string(ignored);
        }
        for (std::string_view word : {"true", "false", "null"}) {
            if (input.starts_with(word)) {
                input.remove_prefix(word.size());
                return true;
            }
        }
        take('-');
        if (!take('0') && !digits()) return false;
        if (take('.') && !digits()) return false;
        if (take('e') || take('E')) {
            if (!take('+')) take('-');
            return digits();
        }
        return true;
    }

    bool object(int depth, bool javaVersion = false) {
        if (!take('{')) return false;
        space();
        if (take('}')) return true;
        do {
            space();
            std::string key;
            if (!string(key)) return false;
            space();
            if (!take(':')) return false;
            space();
            std::string* field = nullptr;
            if (depth == 0) {
                if (key == "id") field = &result.id;
                if (key == "inheritsFrom") field = &result.parent;
                if (key == "jar") field = &result.jar;
                if (key == "mainClass") field = &result.mainClass;
            }
            if (depth == 0 && key == "javaVersion" && peek() == '{') {
                if (!object(1, true)) return false;
            } else if (javaVersion && key == "majorVersion") {
                auto [end, error] = std::from_chars(input.data(), input.data() + input.size(), result.java);
                if (error != std::errc{} || result.java <= 0) return false;
                input.remove_prefix(end - input.data());
            } else if (field) {
                if (!field->empty() || !string(*field) || field->empty()) return false;
            } else if (!value(depth + 1)) return false;
            space();
        } while (take(','));
        return take('}');
    }

public:
    explicit ManifestReader(std::string_view data) : input(data) {}

    std::optional<Manifest> read() {
        space();
        if (!object(0)) return {};
        space();
        if (!input.empty() || result.id.empty()) return {};
        return result;
    }
};

} // namespace Nexora
