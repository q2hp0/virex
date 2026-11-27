#pragma once

#include "common/json_writer.h"
#include "lsp/document.h"
#include "lsp/symbols.h"

#include <cstddef>

namespace virex {
namespace lsp {

json_value prepare_rename(const document& doc, const symbol_index& symbols,
                          std::size_t offset);
json_value rename_symbol(const document& doc, const symbol_index& symbols,
                         std::size_t offset, const std::string& new_name);

} // namespace lsp
} // namespace virex
