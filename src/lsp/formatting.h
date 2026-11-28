#pragma once

#include "common/json_writer.h"
#include "lsp/document.h"
#include "lsp/protocol.h"

#include <string>

namespace virex {
namespace lsp {

// the same indentation pass powers both the language server and `virex fmt`.
std::string format_source(const std::string& src);

json_value format_document(const document& doc);

// indentation edits for the lines touched by requested. line endings are left
// alone, and a final newline is never added by a range request.
json_value format_document_range(const document& doc,
                                 const text_range& requested);

} // namespace lsp
} // namespace virex
