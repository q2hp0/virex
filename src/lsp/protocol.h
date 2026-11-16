#pragma once

#include "common/json_writer.h"

#include <cstddef>
#include <string>

namespace virex {
namespace lsp {

// json-rpc reserves the negative range for transport level failures, while
// servers use the positive range for protocol specific rejections.
constexpr int error_parse = -32700;
constexpr int error_invalid_request = -32600;
constexpr int error_method_not_found = -32601;
constexpr int error_invalid_params = -32602;
constexpr int error_internal = -32603;

// lines are zero based and characters count utf-16 code units, which is the
// unit every lsp client already speaks.
struct text_position {
    std::size_t line = 0;
    std::size_t character = 0;
};

struct text_range {
    text_position start;
    text_position end;
};

json_value position_to_json(const text_position& position);
json_value range_to_json(const text_range& range);
json_value location_to_json(const std::string& uri, const text_range& range);

bool position_from_json(const json_value& value, text_position& out);
bool range_from_json(const json_value& value, text_range& out);

json_value response(const json_value& id, json_value result);
json_value error_response(const json_value& id, int code,
                          const std::string& message);
json_value notification(const std::string& method, json_value params);

} // namespace lsp
} // namespace virex
