#pragma once

#include "common/json_writer.h"
#include "lsp/document.h"
#include "lsp/symbols.h"

#include <cstddef>
#include <string>
#include <vector>

namespace virex {
namespace lsp {

struct completion_item {
    std::string label;
    int kind = 6;
    std::string detail;
    std::string insert_text;
};

// gathers document symbols, language keywords, builtins and registered natives
// that match the word prefix before the cursor. the client is free to filter
// again, but a shorter list keeps large native tables responsive.
std::vector<completion_item> build_completions(const document& doc,
                                               const symbol_index& symbols,
                                               std::size_t offset);

json_value completions_to_json(const std::vector<completion_item>& items);

} // namespace lsp
} // namespace virex
