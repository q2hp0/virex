#pragma once

#include "common/json_writer.h"
#include "lsp/document.h"
#include "lsp/symbols.h"

#include <string>
#include <vector>

namespace virex {
namespace lsp {

struct symbol_document {
    const document* doc = nullptr;
    const symbol_index* symbols = nullptr;
};

// searches every open buffer for module level declarations whose name contains
// the query. an empty query lists all of them, which is what clients send when
// the user opens the symbol picker.
json_value workspace_symbols_to_json(
    const std::vector<symbol_document>& documents, const std::string& query);

} // namespace lsp
} // namespace virex
