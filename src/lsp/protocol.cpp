#include "lsp/protocol.h"

namespace virex {
namespace lsp {

json_value position_to_json(const text_position& position) {
    json_value out = json_value::make_object();
    out.set("line", json_value::make_number(
                        static_cast<double>(position.line)));
    out.set("character", json_value::make_number(
                             static_cast<double>(position.character)));
    return out;
}

json_value range_to_json(const text_range& range) {
    json_value out = json_value::make_object();
    out.set("start", position_to_json(range.start));
    out.set("end", position_to_json(range.end));
    return out;
}

json_value location_to_json(const std::string& uri, const text_range& range) {
    json_value out = json_value::make_object();
    out.set("uri", json_value::make_string(uri));
    out.set("range", range_to_json(range));
    return out;
}

bool position_from_json(const json_value& value, text_position& out) {
    if (!value.is_object()) {
        return false;
    }
    const json_value* line = value.find("line");
    const json_value* character = value.find("character");
    if (line == nullptr || character == nullptr || !line->is_number() ||
        !character->is_number()) {
        return false;
    }
    const double line_value = line->as_number();
    const double character_value = character->as_number();
    if (line_value < 0.0 || character_value < 0.0) {
        return false;
    }
    out.line = static_cast<std::size_t>(line_value);
    out.character = static_cast<std::size_t>(character_value);
    return true;
}

bool range_from_json(const json_value& value, text_range& out) {
    if (!value.is_object()) {
        return false;
    }
    const json_value* start = value.find("start");
    const json_value* end = value.find("end");
    if (start == nullptr || end == nullptr) {
        return false;
    }
    return position_from_json(*start, out.start) &&
           position_from_json(*end, out.end);
}

json_value response(const json_value& id, json_value result) {
    json_value out = json_value::make_object();
    out.set("jsonrpc", json_value::make_string("2.0"));
    out.set("id", id);
    out.set("result", std::move(result));
    return out;
}

json_value error_response(const json_value& id, int code,
                          const std::string& message) {
    json_value error = json_value::make_object();
    error.set("code", json_value::make_number(static_cast<double>(code)));
    error.set("message", json_value::make_string(message));

    json_value out = json_value::make_object();
    out.set("jsonrpc", json_value::make_string("2.0"));
    out.set("id", id);
    out.set("error", std::move(error));
    return out;
}

json_value notification(const std::string& method, json_value params) {
    json_value out = json_value::make_object();
    out.set("jsonrpc", json_value::make_string("2.0"));
    out.set("method", json_value::make_string(method));
    out.set("params", std::move(params));
    return out;
}

} // namespace lsp
} // namespace virex
