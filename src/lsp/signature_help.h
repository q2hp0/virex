#pragma once

#include "common/json_writer.h"
#include "lsp/document.h"
#include "lsp/symbols.h"

#include <cstddef>

namespace virex {
namespace lsp {

json_value signature_help_at(const document& doc, const symbol_index& symbols,
                             std::size_t offset);

} // namespace lsp
} // namespace virex
