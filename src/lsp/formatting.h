#pragma once

#include "common/json_writer.h"
#include "lsp/document.h"

#include <string>

namespace virex {
namespace lsp {

// the same indentation pass powers both the language server and `virex fmt`.
std::string format_source(const std::string& src);

json_value format_document(const document& doc);

} // namespace lsp
} // namespace virex
