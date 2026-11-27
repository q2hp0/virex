#pragma once

#include "common/json_writer.h"
#include "lsp/document.h"

namespace virex {
namespace lsp {

// line based folding ranges for brace blocks and runs of line comments. the
// result is an lsp FoldingRange[] in document order.
json_value folding_ranges(const document& doc);

} // namespace lsp
} // namespace virex
