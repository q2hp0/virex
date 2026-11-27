#pragma once

#include "common/json_writer.h"
#include "lsp/document.h"
#include "lsp/protocol.h"

namespace virex {
namespace lsp {

// quick fixes for the requested range. currently this offers `let` for a local
// `var` binding that is never assigned after its declaration.
json_value code_actions(const document& doc, const text_range& range);

} // namespace lsp
} // namespace virex
