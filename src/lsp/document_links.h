#pragma once

#include "common/json_writer.h"
#include "lsp/document.h"

namespace virex {
namespace lsp {

// makes the path in `import "some/file.vx";` clickable. the target is resolved
// against the directory of the open document, with a lexical path cleanup so
// `..` segments do not leak into the uri.
json_value document_links(const document& doc);

} // namespace lsp
} // namespace virex
