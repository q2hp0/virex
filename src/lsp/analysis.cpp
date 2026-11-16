#include "lsp/analysis.h"

#include "lsp/imports.h"
#include "lsp/uri.h"

namespace virex {
namespace lsp {

document_analysis analyze_document(const document& doc) {
    document_analysis out;
    out.symbols = scan_symbols(doc.text());

    std::string name = uri_to_path(doc.uri());
    if (name.empty()) {
        name = doc.uri();
    }
    const import_environment imports = gather_imports(doc.text(), name);
    out.diagnostics = compile_diagnostics(doc.text(), name, imports.functions,
                                          imports.types);
    return out;
}

} // namespace lsp
} // namespace virex
