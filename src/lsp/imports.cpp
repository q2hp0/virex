#include "lsp/imports.h"

#include "lang/module.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <system_error>

namespace virex {
namespace lsp {

namespace {

namespace fs = std::filesystem;

bool read_text(const fs::path& path, std::string& out) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return false;
    }
    std::ostringstream text;
    text << file.rdbuf();
    out = text.str();
    return true;
}

// mirrors the loader's candidate order. the first regular file wins, which
// keeps an editor and a real run pointed at the same module.
fs::path resolve_import(const std::string& spec, const fs::path& importer) {
    std::vector<fs::path> candidates;
    const fs::path raw(spec);
    const fs::path base = importer.parent_path();
    candidates.push_back(base / raw);
    if (raw.extension().empty()) {
        candidates.push_back(base / (spec + ".vx"));
    }
    for (const fs::path& candidate : candidates) {
        std::error_code error;
        if (fs::is_regular_file(candidate, error)) {
            return candidate;
        }
    }
    return fs::path();
}

std::vector<std::pair<std::string, std::string>> sorted(
    const std::map<std::string, std::string>& entries) {
    return std::vector<std::pair<std::string, std::string>>(entries.begin(),
                                                            entries.end());
}

} // namespace

import_environment gather_imports(const std::string& source,
                                  const std::string& path) {
    import_environment out;
    if (path.empty()) {
        return out;
    }
    const fs::path importer(path);
    module_decls decls;
    try {
        decls = scan_module(source);
    } catch (...) {
        // a lex error belongs to the compiler diagnostics pass, not here.
        return out;
    }

    std::map<std::string, std::string> functions;
    std::map<std::string, std::string> types;

    for (const std::string& spec : decls.imports) {
        const fs::path resolved = resolve_import(spec, importer);
        std::string imported_source;
        if (resolved.empty() || !read_text(resolved, imported_source)) {
            out.unresolved.push_back(spec);
            continue;
        }
        module_decls dependency;
        try {
            dependency = scan_module(imported_source);
        } catch (...) {
            out.unresolved.push_back(spec);
            continue;
        }
        const std::string prefix = "m_" + resolved.filename().string() + "__";
        for (const std::string& name : dependency.functions) {
            // a direct import exposes every top level function by its short
            // name. the mangled target only has to be unique for the compile
            // check, since linking is skipped.
            functions.emplace(name, prefix + name);
        }
        for (const std::string& name : dependency.types) {
            types.emplace(name, prefix + name);
        }
    }

    out.functions = sorted(functions);
    out.types = sorted(types);
    return out;
}

} // namespace lsp
} // namespace virex
