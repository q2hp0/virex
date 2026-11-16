#pragma once

#include <string>
#include <utility>
#include <vector>

namespace virex {
namespace lsp {

// names exported by the direct imports of one buffer. the loader resolves
// these at run time; the server needs the same set while a file is being
// edited, or every call into an imported module would look undefined.
struct import_environment {
    std::vector<std::pair<std::string, std::string>> functions;
    std::vector<std::pair<std::string, std::string>> types;
    std::vector<std::string> unresolved;
};

// resolves imports relative to path using the same rules as the production
// loader: the importing directory first, then an added .vx suffix. include
// directories from a workspace configuration are not known here.
import_environment gather_imports(const std::string& source,
                                  const std::string& path);

} // namespace lsp
} // namespace virex
