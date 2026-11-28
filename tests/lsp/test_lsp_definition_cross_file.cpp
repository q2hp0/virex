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
    require(json_value::parse(body, out, error), "definition output is json");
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
    require(false, "definition response was not produced");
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

json_value position_params(const std::string& uri, const text_position& pos) {
    json_value td = json_value::make_object();
    td.set("uri", json_value::make_string(uri));
    json_value params = json_value::make_object();
    params.set("textDocument", std::move(td));
    params.set("position", position_to_json(pos));
    return params;
}

json_value symbol_result(server& srv, double id, const std::string& method,
                         const std::string& uri, const text_position& pos) {
    send_request(srv, id, method, position_params(uri, pos));
    json_value response = response_with_id(srv, id);
    const json_value* result = response.find("result");
    require(result != nullptr, "symbol result exists");
    return *result;
}

json_value definition_result(server& srv, double id, const std::string& uri,
                             const text_position& pos) {
    return symbol_result(srv, id, "textDocument/definition", uri, pos);
}

json_value declaration_result(server& srv, double id, const std::string& uri,
                              const text_position& pos) {
    return symbol_result(srv, id, "textDocument/declaration", uri, pos);
}

bool has_location(const json_value& locations, const std::string& uri,
                  const text_position& pos) {
    for (const json_value& location : locations.items()) {
        const json_value* found_uri = location.find("uri");
        const json_value* range = location.find("range");
        if (found_uri == nullptr || range == nullptr ||
            found_uri->as_string() != uri) {
            continue;
        }
        const json_value* start = range->find("start");
        if (start != nullptr &&
            start->find("line")->as_number() == static_cast<double>(pos.line) &&
            start->find("character")->as_number() ==
                static_cast<double>(pos.character)) {
            return true;
        }
    }
    return false;
}

} // namespace

void test_lsp_definition_cross_file() {
    server srv;
    const std::string defs = "file:///tmp/cross_defs.vx";
    const std::string use = "file:///tmp/cross_use.vx";
    const std::string defs_source =
        "fn shared(n) {\n"
        "    return n;\n"
        "}\n"
        "type Box {}\n";
    const std::string use_source =
        "fn run() {\n"
        "    return shared(1);\n"
        "}\n";

    send_request(srv, 1, "initialize", json_value::make_object());
    json_value init = response_with_id(srv, 1);
    const json_value* caps = init.find("result")->find("capabilities");
    require(caps != nullptr && caps->find("definitionProvider") != nullptr &&
                caps->find("declarationProvider") != nullptr,
            "definition and declaration capabilities");
    send_notification(srv, "initialized", json_value::make_object());
    send_notification(srv, "textDocument/didOpen",
                      open_params(defs, defs_source));
    send_notification(srv, "textDocument/didOpen",
                      open_params(use, use_source));
    parse_outbox(srv);

    json_value cross =
        definition_result(srv, 2, use, text_position{1, 11});
    require(cross.is_array(), "cross file definition is a location array");
    require_eq(static_cast<std::int64_t>(cross.items().size()), 1,
               "one module level declaration found");
    require(has_location(cross, defs, text_position{0, 3}),
            "cross file definition points at the function name");

    json_value local =
        definition_result(srv, 3, defs, text_position{1, 11});
    require(local.is_object(), "local definition stays a single location");
    const json_value* range = local.find("range");
    require(range != nullptr, "local definition has a range");
    const json_value* start = range->find("start");
    require(start != nullptr &&
                start->find("line")->as_number() == 0.0 &&
                start->find("character")->as_number() == 10.0,
            "local definition points at the parameter");

    json_value declaration =
        declaration_result(srv, 4, use, text_position{1, 11});
    require(declaration.is_array(),
            "declaration is a location array across open buffers");
    require(has_location(declaration, defs, text_position{0, 3}),
            "declaration points at the same lexical declaration");

    json_value missing =
        definition_result(srv, 5, use, text_position{1, 8});
    require(missing.is_array(), "unresolved definition is an empty array");
    require_eq(static_cast<std::int64_t>(missing.items().size()), 0,
               "unknown word has no module level match");
}
