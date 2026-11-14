#include "stdlib/native/data/ini.h"

#include <cctype>

namespace virex {
namespace datax {

namespace {

std::string trim(const std::string& text) {
    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(text[begin]))) {
        ++begin;
    }
    while (end > begin &&
           std::isspace(static_cast<unsigned char>(text[end - 1]))) {
        --end;
    }
    return text.substr(begin, end - begin);
}

std::string unquote(const std::string& value) {
    if (value.size() < 2) {
        return value;
    }
    const char quote = value.front();
    if ((quote == '"' || quote == '\'') && value.back() == quote) {
        return value.substr(1, value.size() - 2);
    }
    return value;
}

ini_section* find_section(std::vector<ini_section>& sections,
                          const std::string& name) {
    for (ini_section& section : sections) {
        if (section.name == name) {
            return &section;
        }
    }
    return nullptr;
}

void put(ini_section& section, const std::string& key,
         const std::string& value) {
    for (auto& entry : section.entries) {
        if (entry.first == key) {
            entry.second = value;
            return;
        }
    }
    section.entries.emplace_back(key, value);
}

} // namespace

bool parse_ini(const std::string& text, std::vector<ini_section>& out) {
    out.clear();
    ini_section* current = nullptr;
    std::size_t at = 0;
    while (at <= text.size()) {
        const std::size_t newline = text.find('\n', at);
        const std::size_t stop =
            newline == std::string::npos ? text.size() : newline;
        std::string line = text.substr(at, stop - at);
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        at = newline == std::string::npos ? text.size() + 1 : newline + 1;

        const std::string trimmed = trim(line);
        if (trimmed.empty() || trimmed[0] == ';' || trimmed[0] == '#') {
            continue;
        }
        if (trimmed[0] == '[') {
            const std::size_t close = trimmed.find(']');
            if (close == std::string::npos) {
                out.clear();
                return false;
            }
            const std::string name = trim(trimmed.substr(1, close - 1));
            ini_section* existing = find_section(out, name);
            if (existing == nullptr) {
                ini_section fresh;
                fresh.name = name;
                out.push_back(std::move(fresh));
                current = &out.back();
            } else {
                current = existing;
            }
            continue;
        }
        const std::size_t equals = trimmed.find('=');
        if (equals == std::string::npos) {
            // a bare word is not a pair, and failing the whole file over one
            // stray line would make parsing a hand edited config miserable.
            continue;
        }
        if (current == nullptr) {
            ini_section fresh;
            out.push_back(std::move(fresh));
            current = &out.back();
        }
        const std::string key = trim(trimmed.substr(0, equals));
        if (key.empty()) {
            continue;
        }
        put(*current, key, unquote(trim(trimmed.substr(equals + 1))));
    }
    return true;
}

std::string build_ini(const std::vector<ini_section>& sections) {
    std::string out;
    bool first = true;
    for (const ini_section& section : sections) {
        if (!section.entries.empty() || !section.name.empty()) {
            if (!first) {
                out.push_back('\n');
            }
            first = false;
        }
        if (!section.name.empty()) {
            out.push_back('[');
            out += section.name;
            out.push_back(']');
            out.push_back('\n');
        }
        for (const auto& entry : section.entries) {
            out += entry.first;
            out += " = ";
            out += entry.second;
            out.push_back('\n');
        }
    }
    return out;
}

} // namespace datax
} // namespace virex
