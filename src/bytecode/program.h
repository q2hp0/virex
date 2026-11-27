#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace virex {

// names carry a module prefix after linking (m3__Point). diagnostics and
// formatting should show only the source level part.
inline std::string display_symbol_name(const std::string& name) {
    if (name.size() > 3 && name[0] == 'm') {
        std::size_t at = name.find("__");
        if (at != std::string::npos && at > 1) {
            bool digits = true;
            for (std::size_t i = 1; i < at; ++i) {
                if (name[i] < '0' || name[i] > '9') {
                    digits = false;
                    break;
                }
            }
            if (digits) {
                return name.substr(at + 2);
            }
        }
    }
    return name;
}

struct function_info {
    std::string name;
    std::uint16_t arity = 0;
    // smallest number of arguments a caller may pass. defaults fill the gap
    // with null at entry, and the compiled body assigns each default in turn.
    // older containers set this to arity.
    std::uint16_t min_arity = 0;
    std::uint16_t locals = 0;
    std::uint16_t slots = 0;
    std::uint32_t entry = 0;
    std::uint32_t end = 0;
    std::uint32_t max_stack = 0;
};

// maps a bytecode offset back to a line in the original source. only offsets
// where the source line changes are stored, so lookups walk backwards to the
// nearest entry. file indexes program::files, which stays empty for single
// file programs and for artifacts written before version 5.
struct line_info {
    std::uint32_t offset = 0;
    std::uint32_t line = 0;
    std::uint32_t file = 0;
};

// one user defined record type. field_index and method_index are indexed by
// member id (program::members) and hold 0xffff when the type has no such
// member, so dispatch is a pair of array reads.
struct struct_info {
    std::string name;
    std::vector<std::string> fields;
    std::vector<std::uint16_t> field_index;
    std::vector<std::uint16_t> method_index;
    // encoded type descriptor per field, parallel to fields. an empty entry
    // means the field was declared without a type and accepts any value.
    std::vector<std::string> field_types;
};

struct program {
    std::vector<std::uint8_t> code;
    std::vector<function_info> functions;
    // source files referenced by the line table, relative to the directory of
    // the entry file so the same tree seals to the same digest anywhere
    std::vector<std::string> files;
    std::vector<line_info> lines;
    std::vector<struct_info> structs;
    std::vector<std::string> members;
    // native slot id -> native name. empty when the program predates this
    // table; the vm re-resolves these names against the current native table
    // so a saved artifact can survive registration order changes.
    std::vector<std::string> native_names;
    std::uint32_t global_count = 0;
    std::string name;

    const function_info* function_at(std::uint32_t pc) const {
        for (const auto& f : functions) {
            if (pc >= f.entry && pc < f.end) {
                return &f;
            }
        }
        return nullptr;
    }

    // nearest source line at or before pc, or nullptr when the program has no
    // line table or pc is before the first mapped instruction
    const line_info* line_at(std::uint32_t pc) const {
        if (lines.empty()) {
            return nullptr;
        }
        auto it = std::upper_bound(
            lines.begin(), lines.end(), pc,
            [](std::uint32_t at, const line_info& e) { return at < e.offset; });
        if (it == lines.begin()) {
            return nullptr;
        }
        --it;
        return &*it;
    }

    // file name a line entry points at, or nullptr when the artifact predates
    // the file table and only knows line numbers
    const std::string* source_file(const line_info* where) const {
        if (where == nullptr || where->file >= files.size()) {
            return nullptr;
        }
        return &files[where->file];
    }
};

} // namespace virex
