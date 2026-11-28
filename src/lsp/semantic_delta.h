#pragma once

#include "common/json_writer.h"
#include "lsp/document.h"
#include "lsp/symbols.h"

#include <string>
#include <vector>

namespace virex {
namespace lsp {

// decoded token tuples used to turn two full token results into one inclusive
// delta edit. positions are absolute lines and columns again.
struct absolute_token {
    std::size_t line = 0;
    std::size_t start = 0;
    std::size_t length = 0;
    int type = 0;
    int modifiers = 0;
};

std::vector<double> token_values(const json_value& result);
json_value token_array(const std::vector<double>& values);
std::vector<absolute_token> decode_tokens(const std::vector<double>& values);

// returns either an empty edits array when nothing changed, or one edit that
// replaces the middle between the common prefix and suffix.
json_value semantic_delta(const std::vector<double>& previous,
                          const std::vector<double>& current,
                          const std::string& result_id);

} // namespace lsp
} // namespace virex
