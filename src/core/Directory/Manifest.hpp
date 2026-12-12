#pragma once
#include "../JsonReader.hpp"

#include <optional>
#include <map>
#include <vector>
#include <charconv>
#include <string>
#include <string_view>

namespace Nexora {

struct Manifest {
    int java = 0;
    std::string id, parent, jar, mainClass;
};

struct JsonValue {
    std::string text;
    std::map<std::string, JsonValue> fields;
    std::vector<JsonValue> items;

    const JsonValue& operator[](const std::string& key) const {
        static const JsonValue empty;
        auto it = fields.find(key);
        return it == fields.end() ? empty : it->second;
    }
};

// Only retain the complete tree when preparing a launch.
class ManifestReader : private JsonReader {
    Manifest result;

    bool digits() {
        auto size = input.size();
        while (peek() >= '0' && peek() <= '9') input.remove_prefix(1);
        return size != input.size();
    }

    bool value(int depth, JsonValue* node) {
        if (depth > 64) return false;
        space();
        if (peek() == '{') return object(depth, false, node);
        if (take('[')) {
            space();
            if (take(']')) return true;
            do {
                if (!value(depth + 1, node ? &node->items.emplace_back() : nullptr)) return false;
                space();
            } while (take(','));
            return take(']');
        }
        if (peek() == '"') {
            std::string ignored;
            return string(node ? node->text : ignored);
        }
        for (std::string_view word : {"true", "false", "null"}) {
            if (input.starts_with(word)) {
                if (node) node->text = word;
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

    bool object(int depth, bool javaVersion, JsonValue* node) {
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
            if (node) {
                if (!value(depth + 1, &node->fields[key])) return false;
            } else if (depth == 0 && key == "javaVersion" && peek() == '{') {
                if (!object(1, true, nullptr)) return false;
            } else if (javaVersion && key == "majorVersion") {
                auto [end, error] = std::from_chars(input.data(), input.data() + input.size(), result.java);
                if (error != std::errc{} || result.java <= 0) return false;
                input.remove_prefix(end - input.data());
            } else if (field) {
                if (!field->empty() || !string(*field) || field->empty()) return false;
            } else if (!value(depth + 1, nullptr)) return false;
            space();
        } while (take(','));
        return take('}');
    }

public:
    explicit ManifestReader(std::string_view data) : JsonReader(data) {}

    std::optional<JsonValue> document() {
        JsonValue root;
        space();
        if (!object(0, false, &root)) return {};
        space();
        if (!input.empty()) return {};
        return root;
    }

    std::optional<Manifest> read() {
        space();
        if (!object(0, false, nullptr)) return {};
        space();
        if (!input.empty() || result.id.empty()) return {};
        return result;
    }
};

} // namespace Nexora
