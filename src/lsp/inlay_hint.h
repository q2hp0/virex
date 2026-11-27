#pragma once

#include "common/json_writer.h"
#include "lsp/document.h"
#include "lsp/protocol.h"
#include "lsp/symbols.h"

namespace virex {
namespace lsp {

// parameter-name hints at call sites. when range is set, hints outside it are
// dropped so a client asking for one visible region gets only that region.
json_value inlay_hints(const document& doc, const symbol_index& symbols,
                       const text_range* range = nullptr);

} // namespace lsp
} // namespace virex
