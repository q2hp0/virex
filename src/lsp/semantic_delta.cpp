#include "lsp/semantic_delta.h"

#include <algorithm>
#include <tuple>
#include <utility>

namespace virex {
namespace lsp {

namespace {

constexpr std::size_t tuple_width = 5;

bool same(const absolute_token& left, const absolute_token& right) {
    return std::tie(left.line, left.start, left.length, left.type,
                    left.modifiers) ==
           std::tie(right.line, right.start, right.length, right.type,
                    right.modifiers);
}

std::vector<double> encode_range(const std::vector<absolute_token>& tokens,
                                 std::size_t begin, std::size_t end) {
    std::vector<double> out;
    out.reserve((end - begin) * tuple_width);
    const absolute_token* anchor = begin == 0 ? nullptr : &tokens[begin - 1];
    for (std::size_t i = begin; i < end; ++i) {
        const absolute_token& token = tokens[i];
        const std::size_t base_line = anchor == nullptr ? 0 : anchor->line;
        const std::size_t base_start = anchor == nullptr ? 0 : anchor->start;
        const std::size_t delta_line = token.line - base_line;
        const std::size_t delta_start =
            delta_line == 0 ? token.start - base_start : token.start;
        out.push_back(static_cast<double>(delta_line));
        out.push_back(static_cast<double>(delta_start));
        out.push_back(static_cast<double>(token.length));
        out.push_back(static_cast<double>(token.type));
        out.push_back(static_cast<double>(token.modifiers));
        anchor = &token;
    }
    return out;
}

} // namespace

std::vector<double> token_values(const json_value& result) {
    std::vector<double> out;
    const json_value* data = result.find("data");
    if (data == nullptr || !data->is_array()) {
        return out;
    }
    for (const json_value& value : data->items()) {
        if (value.is_number()) {
            out.push_back(value.as_number());
        }
    }
    return out;
}

json_value token_array(const std::vector<double>& values) {
    json_value out = json_value::make_array();
    for (double value : values) {
        out.push(json_value::make_number(value));
    }
    return out;
}

std::vector<absolute_token> decode_tokens(const std::vector<double>& values) {
    std::vector<absolute_token> out;
    std::size_t line = 0;
    std::size_t start = 0;
    for (std::size_t i = 0; i + tuple_width <= values.size(); i += tuple_width) {
        absolute_token token;
        const std::size_t delta_line = static_cast<std::size_t>(values[i]);
        const std::size_t delta_start = static_cast<std::size_t>(values[i + 1]);
        token.line = line + delta_line;
        token.start = delta_line == 0 ? start + delta_start : delta_start;
        token.length = static_cast<std::size_t>(values[i + 2]);
        token.type = static_cast<int>(values[i + 3]);
        token.modifiers = static_cast<int>(values[i + 4]);
        out.push_back(token);
        line = token.line;
        start = token.start;
    }
    return out;
}

json_value semantic_delta(const std::vector<double>& previous,
                          const std::vector<double>& current,
                          const std::string& result_id) {
    const std::vector<absolute_token> before = decode_tokens(previous);
    const std::vector<absolute_token> after = decode_tokens(current);

    std::size_t prefix = 0;
    while (prefix < before.size() && prefix < after.size() &&
           same(before[prefix], after[prefix])) {
        ++prefix;
    }
    std::size_t suffix = 0;
    while (suffix < before.size() - prefix && suffix < after.size() - prefix &&
           same(before[before.size() - 1 - suffix],
                after[after.size() - 1 - suffix])) {
        ++suffix;
    }

    json_value edits = json_value::make_array();
    if (prefix < before.size() || prefix < after.size()) {
        json_value edit = json_value::make_object();
        edit.set("start", json_value::make_number(
                              static_cast<double>(prefix * tuple_width)));
        edit.set("deleteCount",
                 json_value::make_number(static_cast<double>(
                     (before.size() - prefix - suffix) * tuple_width)));
        edit.set("data", token_array(encode_range(after, prefix,
                                                  after.size() - suffix)));
        edits.push(std::move(edit));
    }

    json_value out = json_value::make_object();
    out.set("resultId", json_value::make_string(result_id));
    out.set("edits", std::move(edits));
    return out;
}

} // namespace lsp
} // namespace virex
