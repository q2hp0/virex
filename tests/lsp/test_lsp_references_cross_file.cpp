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
    require(json_value::parse(body, out, error), "references output is json");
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
    require(false, "references response was not produced");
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

json_value reference_params(const std::string& uri, const text_position& pos,
                            bool include_declaration) {
    json_value td = json_value::make_object();
    td.set("uri", json_value::make_string(uri));
    json_value context = json_value::make_object();
    context.set("includeDeclaration",
                json_value::make_bool(include_declaration));
    json_value params = json_value::make_object();
    params.set("textDocument", std::move(td));
    params.set("position", position_to_json(pos));
    params.set("context", std::move(context));
    return params;
}

json_value reference_result(server& srv, double id, const std::string& uri,
                            const text_position& pos,
                            bool include_declaration) {
    send_request(srv, id, "textDocument/references",
                 reference_params(uri, pos, include_declaration));
    json_value response = response_with_id(srv, id);
    const json_value* result = response.find("result");
    require(result != nullptr && result->is_array(),
            "references result is an array");
    return *result;
}

std::size_t count_uri(const json_value& locations, const std::string& uri) {
    std::size_t count = 0;
    for (const json_value& location : locations.items()) {
        const json_value* found = location.find("uri");
        if (found != nullptr && found->as_string() == uri) {
            count++;
        }
    }
    return count;
}

} // namespace

void test_lsp_references_cross_file() {
    server srv;
    const std::string defs = "file:///tmp/refs_defs.vx";
    const std::string use = "file:///tmp/refs_use.vx";
    const std::string defs_source =
        "fn shared(n) {\n"
        "    return n;\n"
        "}\n";
    const std::string use_source =
        "fn run() {\n"
        "    let n = 9;\n"
        "    shared(1);\n"
        "    return shared(n) + n;\n"
        "}\n";

    send_request(srv, 1, "initialize", json_value::make_object());
    response_with_id(srv, 1);
    send_notification(srv, "initialized", json_value::make_object());
    send_notification(srv, "textDocument/didOpen",
                      open_params(defs, defs_source));
    send_notification(srv, "textDocument/didOpen",
                      open_params(use, use_source));
    parse_outbox(srv);

    json_value with_declaration =
        reference_result(srv, 2, use, text_position{2, 6}, true);
    require_eq(static_cast<std::int64_t>(with_declaration.items().size()), 3,
               "module level references include both buffers");
    require_eq(static_cast<std::int64_t>(count_uri(with_declaration, defs)), 1,
               "declaration buffer contributes one occurrence");
    require_eq(static_cast<std::int64_t>(count_uri(with_declaration, use)), 2,
               "use buffer contributes two calls");

    json_value without_declaration =
        reference_result(srv, 3, use, text_position{2, 6}, false);
    require_eq(static_cast<std::int64_t>(without_declaration.items().size()), 2,
               "declaration can be excluded across buffers");
    require_eq(
        static_cast<std::int64_t>(count_uri(without_declaration, defs)), 0,
        "excluded declaration is gone");

    json_value local =
        reference_result(srv, 4, defs, text_position{1, 11}, true);
    require_eq(static_cast<std::int64_t>(local.items().size()), 2,
               "local references stay in their own buffer");
    require_eq(static_cast<std::int64_t>(count_uri(local, use)), 0,
               "same named local in another buffer is ignored");
}
