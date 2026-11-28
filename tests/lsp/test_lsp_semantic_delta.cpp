#include "test_harness.h"

#include "lsp/protocol.h"
#include "lsp/server.h"

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace {

using virex::json_value;
using namespace virex::lsp;

struct tuple {
    std::size_t line = 0;
    std::size_t start = 0;
    std::size_t length = 0;
    int type = 0;
    int modifiers = 0;

    bool operator==(const tuple& other) const {
        return line == other.line && start == other.start &&
               length == other.length && type == other.type &&
               modifiers == other.modifiers;
    }
};

json_value parse_body(const std::string& body) {
    json_value out;
    std::string error;
    require(json_value::parse(body, out, error), "delta output is json");
    return out;
}

std::vector<json_value> parse_outbox(server& srv) {
    std::vector<json_value> out;
    for (const std::string& body : srv.take_outbox()) {
        out.push_back(parse_body(body));
    }
    return out;
}

void send_request(server& srv, double id, const std::string& method,
                  json_value params) {
    json_value request = json_value::make_object();
    request.set("jsonrpc", json_value::make_string("2.0"));
    request.set("id", json_value::make_number(id));
    request.set("method", json_value::make_string(method));
    request.set("params", std::move(params));
    srv.handle_message(request.dump(0));
}

void send_notification(server& srv, const std::string& method,
                       json_value params) {
    json_value request = json_value::make_object();
    request.set("jsonrpc", json_value::make_string("2.0"));
    request.set("method", json_value::make_string(method));
    request.set("params", std::move(params));
    srv.handle_message(request.dump(0));
}

json_value response_with_id(server& srv, double id) {
    for (json_value& message : parse_outbox(srv)) {
        const json_value* found = message.find("id");
        if (found != nullptr && found->is_number() && found->as_number() == id) {
            return message;
        }
    }
    require(false, "delta response was not produced");
    return json_value::make_null();
}

json_value document_params(const std::string& uri) {
    json_value td = json_value::make_object();
    td.set("uri", json_value::make_string(uri));
    json_value params = json_value::make_object();
    params.set("textDocument", std::move(td));
    return params;
}

std::vector<double> numbers(const json_value* value) {
    std::vector<double> out;
    require(value != nullptr && value->is_array(), "expected a number array");
    for (const json_value& item : value->items()) {
        require(item.is_number(), "token data holds numbers");
        out.push_back(item.as_number());
    }
    return out;
}

std::vector<tuple> decode(const std::vector<double>& values) {
    std::vector<tuple> out;
    std::size_t line = 0;
    std::size_t start = 0;
    for (std::size_t i = 0; i + 5 <= values.size(); i += 5) {
        tuple item;
        const std::size_t delta_line = static_cast<std::size_t>(values[i]);
        const std::size_t delta_start = static_cast<std::size_t>(values[i + 1]);
        item.line = line + delta_line;
        item.start = delta_line == 0 ? start + delta_start : delta_start;
        item.length = static_cast<std::size_t>(values[i + 2]);
        item.type = static_cast<int>(values[i + 3]);
        item.modifiers = static_cast<int>(values[i + 4]);
        out.push_back(item);
        line = item.line;
        start = item.start;
    }
    return out;
}

std::vector<double> encode(const std::vector<tuple>& tokens) {
    std::vector<double> out;
    std::size_t line = 0;
    std::size_t start = 0;
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const tuple& item = tokens[i];
        const std::size_t base_line = i == 0 ? 0 : line;
        const std::size_t base_start = i == 0 ? 0 : start;
        const std::size_t delta_line = item.line - base_line;
        const std::size_t delta_start =
            delta_line == 0 ? item.start - base_start : item.start;
        out.push_back(static_cast<double>(delta_line));
        out.push_back(static_cast<double>(delta_start));
        out.push_back(static_cast<double>(item.length));
        out.push_back(static_cast<double>(item.type));
        out.push_back(static_cast<double>(item.modifiers));
        line = item.line;
        start = item.start;
    }
    return out;
}

std::vector<double> apply_edit(const std::vector<double>& before,
                               const json_value& edit) {
    std::vector<tuple> tokens = decode(before);
    const std::size_t begin = static_cast<std::size_t>(
        edit.find("start")->as_number() / 5);
    const std::size_t count = static_cast<std::size_t>(
        edit.find("deleteCount")->as_number() / 5);
    const std::vector<double> replacement = numbers(edit.find("data"));
    tuple previous = begin == 0 ? tuple{} : tokens[begin - 1];
    std::vector<tuple> middle;
    for (std::size_t i = 0; i + 5 <= replacement.size(); i += 5) {
        tuple item;
        const std::size_t delta_line = static_cast<std::size_t>(replacement[i]);
        const std::size_t delta_start = static_cast<std::size_t>(replacement[i + 1]);
        item.line = previous.line + delta_line;
        item.start = delta_line == 0 ? previous.start + delta_start : delta_start;
        item.length = static_cast<std::size_t>(replacement[i + 2]);
        item.type = static_cast<int>(replacement[i + 3]);
        item.modifiers = static_cast<int>(replacement[i + 4]);
        middle.push_back(item);
        previous = item;
    }
    tokens.erase(tokens.begin() + static_cast<std::ptrdiff_t>(begin),
                 tokens.begin() + static_cast<std::ptrdiff_t>(begin + count));
    tokens.insert(tokens.begin() + static_cast<std::ptrdiff_t>(begin),
                  middle.begin(), middle.end());
    return encode(tokens);
}

} // namespace

void test_lsp_semantic_delta() {
    server srv;
    const std::string uri = "file:///tmp/tokens.vx";
    const std::string source =
        "fn add(a, b) {\n"
        "    return a + b;\n"
        "}\n";
    const std::string changed =
        "fn add(a, b) {\n"
        "    return a - b;\n"
        "}\n"
        "\n"
        "fn main() {\n"
        "    return add(1, 2);\n"
        "}\n";

    send_request(srv, 1, "initialize", json_value::make_object());
    json_value init = response_with_id(srv, 1);
    const json_value* caps = init.find("result")->find("capabilities");
    const json_value* semantic = caps->find("semanticTokensProvider");
    require(semantic != nullptr && semantic->is_object(), "semantic token caps");
    const json_value* full = semantic->find("full");
    require(full != nullptr && full->is_object() &&
                full->find("delta") != nullptr && full->find("delta")->as_bool(),
            "delta capability");

    send_notification(srv, "initialized", json_value::make_object());
    send_notification(srv, "textDocument/didOpen", [&] {
        json_value td = json_value::make_object();
        td.set("uri", json_value::make_string(uri));
        td.set("languageId", json_value::make_string("virex"));
        td.set("version", json_value::make_number(1));
        td.set("text", json_value::make_string(source));
        json_value params = json_value::make_object();
        params.set("textDocument", std::move(td));
        return params;
    }());
    parse_outbox(srv); // diagnostics

    send_request(srv, 2, "textDocument/semanticTokens/full", document_params(uri));
    json_value first = response_with_id(srv, 2);
    const json_value* first_result = first.find("result");
    const std::string first_id = first_result->find("resultId")->as_string();
    const std::vector<double> first_data = numbers(first_result->find("data"));
    require(!first_id.empty() && !first_data.empty(), "full result has id and data");

    // no edits when the buffer did not change
    json_value same_params = document_params(uri);
    same_params.set("previousResultId", json_value::make_string(first_id));
    send_request(srv, 3, "textDocument/semanticTokens/full/delta",
                 std::move(same_params));
    json_value same = response_with_id(srv, 3);
    const json_value* same_result = same.find("result");
    require(same_result != nullptr && same_result->find("edits") != nullptr,
            "delta result has edits");
    require_eq(static_cast<std::int64_t>(
                   same_result->find("edits")->items().size()),
               0, "unchanged buffer has no edits");
    const std::string second_id = same_result->find("resultId")->as_string();
    require(second_id != first_id, "each delta result gets a fresh id");

    // change the buffer, then apply the returned edit to the previous data
    json_value change = document_params(uri);
    json_value content = json_value::make_array();
    json_value replacement = json_value::make_object();
    replacement.set("text", json_value::make_string(changed));
    content.push(std::move(replacement));
    change.set("contentChanges", std::move(content));
    change.set("version", json_value::make_number(2));
    send_notification(srv, "textDocument/didChange", std::move(change));
    parse_outbox(srv); // diagnostics

    json_value delta_params = document_params(uri);
    delta_params.set("previousResultId", json_value::make_string(second_id));
    send_request(srv, 4, "textDocument/semanticTokens/full/delta",
                 std::move(delta_params));
    json_value delta = response_with_id(srv, 4);
    const json_value* delta_result = delta.find("result");
    require(delta_result != nullptr && delta_result->find("edits") != nullptr,
            "changed buffer returns a delta");
    const json_value* edits = delta_result->find("edits");
    require_eq(static_cast<std::int64_t>(edits->items().size()), 1,
               "one edit replaces the changed middle");

    const std::vector<double> patched = apply_edit(first_data, edits->items()[0]);
    send_request(srv, 5, "textDocument/semanticTokens/full", document_params(uri));
    json_value latest = response_with_id(srv, 5);
    const std::vector<double> expected =
        numbers(latest.find("result")->find("data"));
    require(decode(patched) == decode(expected),
            "applied delta matches a fresh full result");

    // an unknown id falls back to a full result instead of a bogus edit
    json_value stale = document_params(uri);
    stale.set("previousResultId", json_value::make_string("stale"));
    send_request(srv, 6, "textDocument/semanticTokens/full/delta",
                 std::move(stale));
    json_value fallback = response_with_id(srv, 6);
    require(fallback.find("result")->find("data") != nullptr,
            "stale ids return full token data");
}
