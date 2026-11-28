#include "test_harness.h"

#include "lsp/protocol.h"
#include "lsp/server.h"

#include <string>
#include <vector>

namespace {

using virex::json_value;
using namespace virex::lsp;

json_value parse_body(const std::string& body) {
    json_value out;
    std::string error;
    require(json_value::parse(body, out, error), "range output is json");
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
    require(false, "range formatting response was not produced");
    return json_value::make_null();
}

json_value open_params(const std::string& uri, const std::string& text) {
    json_value td = json_value::make_object();
    td.set("uri", json_value::make_string(uri));
    td.set("languageId", json_value::make_string("virex"));
    td.set("version", json_value::make_number(1));
    td.set("text", json_value::make_string(text));
    json_value params = json_value::make_object();
    params.set("textDocument", std::move(td));
    return params;
}

json_value range_params(const std::string& uri, const text_range& range) {
    json_value td = json_value::make_object();
    td.set("uri", json_value::make_string(uri));
    json_value options = json_value::make_object();
    options.set("tabSize", json_value::make_number(4));
    json_value params = json_value::make_object();
    params.set("textDocument", std::move(td));
    params.set("range", range_to_json(range));
    params.set("options", std::move(options));
    return params;
}

} // namespace

void test_lsp_range_formatting() {
    server srv;
    const std::string uri = "file:///tmp/range_server.vx";
    const std::string messy =
        "fn main() {\n"
        "let x = 1;\n"
        "}\n";

    send_request(srv, 1, "initialize", json_value::make_object());
    json_value init = response_with_id(srv, 1);
    const json_value* caps = init.find("result")->find("capabilities");
    require(caps != nullptr &&
                caps->find("documentFormattingProvider") != nullptr &&
                caps->find("documentRangeFormattingProvider") != nullptr,
            "formatting capabilities include range formatting");
    send_notification(srv, "initialized", json_value::make_object());
    send_notification(srv, "textDocument/didOpen", open_params(uri, messy));
    parse_outbox(srv);

    send_request(srv, 2, "textDocument/rangeFormatting",
                 range_params(uri, text_range{text_position{1, 0},
                                              text_position{2, 0}}));
    json_value response = response_with_id(srv, 2);
    const json_value* result = response.find("result");
    require(result != nullptr && result->is_array(),
            "range formatting result is an array");
    require_eq(static_cast<std::int64_t>(result->items().size()), 1,
               "one line inside the range needs an edit");
    const json_value* edit = &result->items()[0];
    require(edit->find("newText")->as_string() == "    let x = 1;",
            "range edit fixes the selected line");

    send_request(srv, 3, "textDocument/rangeFormatting",
                 range_params(uri, text_range{text_position{0, 0},
                                              text_position{1, 0}}));
    json_value first_line_only = response_with_id(srv, 3);
    const json_value* edits = first_line_only.find("result");
    require_eq(static_cast<std::int64_t>(edits->items().size()), 0,
               "untouched lines in a range produce no edits");
}
