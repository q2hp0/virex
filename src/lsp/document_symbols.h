#pragma once

#include "common/json_writer.h"
#include "lsp/document.h"
#include "lsp/symbols.h"

namespace virex {
namespace lsp {

// top level declarations only. fields and locals stay out of the outline and
// remain reachable through hover and completion.
json_value document_symbols_to_json(const document& doc,
                                    const symbol_index& symbols);

} // namespace lsp
} // namespace virex
