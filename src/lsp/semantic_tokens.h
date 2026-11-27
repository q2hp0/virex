#pragma once

#include "common/json_writer.h"
#include "lsp/document.h"
#include "lsp/symbols.h"

namespace virex {
namespace lsp {

json_value semantic_tokens_full(const document& doc, const symbol_index& symbols);
json_value semantic_tokens_range(const document& doc, const symbol_index& symbols,
                                 const text_range& range);
json_value semantic_tokens_legend();

} // namespace lsp
} // namespace virex
