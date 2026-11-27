#pragma once

#include "common/json_writer.h"
#include "lsp/document.h"
#include "lsp/protocol.h"

#include <vector>

namespace virex {
namespace lsp {

// expand-selection chains for the requested positions, innermost first. each
// chain walks word/string -> bracket group -> line -> whole document.
json_value selection_ranges(const document& doc,
                            const std::vector<text_position>& positions);

} // namespace lsp
} // namespace virex
