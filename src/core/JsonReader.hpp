#pragma once

#include <string>
#include <string_view>

namespace Nexora {

class JsonReader {
protected:
    explicit JsonReader(std::string_view data) : input(data) {}

    std::string_view input;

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
};

} // namespace Nexora
