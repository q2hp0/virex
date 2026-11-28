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
    require(json_value::parse(body, out, error), "type definition output is json");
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
    require(false, "type definition response was not produced");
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

bool has_location(const json_value& locations, const text_position& pos) {
    for (const json_value& location : locations.items()) {
        const json_value* range = location.find("range");
        if (range == nullptr) {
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

json_value request_locations(server& srv, double id,
                             const std::string& uri,
                             const text_position& pos) {
    send_request(srv, id, "textDocument/typeDefinition",
                 position_params(uri, pos));
    json_value response = response_with_id(srv, id);
    const json_value* result = response.find("result");
    require(result != nullptr && result->is_array(),
            "type definition result is an array");
    return *result;
}

} // namespace

void test_lsp_type_definition() {
    server srv;
    const std::string uri = "file:///tmp/type_def.vx";
    const std::string source =
        "interface Shape {\n"
        "    fn area(self): real;\n"
        "}\n"
        "type Owner {\n"
        "    name: string,\n"
        "}\n"
        "type Circle {\n"
        "    radius: real,\n"
        "    owner: Owner,\n"
        "}\n"
        "fn show(s: Shape): Shape {\n"
        "    return Circle(Owner(\"x\"));\n"
        "}\n";

    send_request(srv, 1, "initialize", json_value::make_object());
    json_value init = response_with_id(srv, 1);
    const json_value* caps = init.find("result")->find("capabilities");
    require(caps != nullptr && caps->find("typeDefinitionProvider") != nullptr,
            "type definition capability");

    send_notification(srv, "initialized", json_value::make_object());
    send_notification(srv, "textDocument/didOpen", open_params(uri, source));
    parse_outbox(srv);

    json_value from_annotation = request_locations(srv, 2, uri, {10, 12});
    require_eq(static_cast<std::int64_t>(from_annotation.items().size()), 1,
               "annotation resolves to one interface");
    require(has_location(from_annotation, {0, 10}),
            "interface declaration found from annotation");

    json_value from_parameter = request_locations(srv, 3, uri, {10, 8});
    require(has_location(from_parameter, {0, 10}),
            "parameter resolves to its annotated type");

    json_value from_return = request_locations(srv, 4, uri, {10, 20});
    require(has_location(from_return, {0, 10}),
            "return type resolves to its declaration");

    json_value from_field = request_locations(srv, 5, uri, {8, 6});
    require_eq(static_cast<std::int64_t>(from_field.items().size()), 1,
               "field annotation resolves to one type");
    require(has_location(from_field, {3, 5}),
            "owner field resolves to Owner");

    json_value from_constructor =
        request_locations(srv, 6, uri, {11, 13});
    require(has_location(from_constructor, {6, 5}),
            "constructor use resolves to Circle");

    json_value from_builtin = request_locations(srv, 7, uri, {1, 18});
    require_eq(static_cast<std::int64_t>(from_builtin.items().size()), 0,
               "builtin types have no source declaration");
}
