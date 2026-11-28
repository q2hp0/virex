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
    require(json_value::parse(body, out, error), "implementation output is json");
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
    require(false, "implementation response was not produced");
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

bool has_location(const json_value& locations, const std::string& uri,
                  const text_position& pos) {
    for (const json_value& location : locations.items()) {
        const json_value* range = location.find("range");
        if (location.find("uri")->as_string() != uri || range == nullptr) {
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

void test_lsp_implementation() {
    server srv;
    const std::string first = "file:///tmp/impl.vx";
    const std::string second = "file:///tmp/impl_other.vx";
    const std::string source =
        "interface Speak {\n"
        "    fn say(self);\n"
        "}\n"
        "\n"
        "type Dog {}\n"
        "type Cat {}\n"
        "\n"
        "fn Dog.say(self) {\n"
        "    println(\"woof\");\n"
        "}\n"
        "\n"
        "fn Cat.say(self) {\n"
        "    println(\"meow\");\n"
        "}\n";
    const std::string other =
        "fn Bird.say(self) {\n"
        "    println(\"tweet\");\n"
        "}\n";

    send_request(srv, 1, "initialize", json_value::make_object());
    json_value init = response_with_id(srv, 1);
    const json_value* caps = init.find("result")->find("capabilities");
    require(caps != nullptr && caps->find("implementationProvider") != nullptr,
            "implementation capability");

    send_notification(srv, "initialized", json_value::make_object());
    send_notification(srv, "textDocument/didOpen", open_params(first, source));
    send_notification(srv, "textDocument/didOpen", open_params(second, other));
    parse_outbox(srv); // diagnostics for both buffers

    // the interface method points at all three record implementations
    send_request(srv, 2, "textDocument/implementation",
                 position_params(first, {1, 7}));
    json_value from_interface = response_with_id(srv, 2);
    const json_value* locations = from_interface.find("result");
    require(locations != nullptr && locations->is_array(),
            "interface implementations are an array");
    require_eq(static_cast<std::int64_t>(locations->items().size()), 3,
               "three record methods implement the interface");
    require(has_location(*locations, first, {7, 7}), "dog implementation found");
    require(has_location(*locations, first, {11, 7}), "cat implementation found");
    require(has_location(*locations, second, {0, 8}), "bird implementation found");

    // a record method points back at the interface declaration
    send_request(srv, 3, "textDocument/implementation",
                 position_params(first, {7, 7}));
    json_value from_record = response_with_id(srv, 3);
    const json_value* declarations = from_record.find("result");
    require_eq(static_cast<std::int64_t>(declarations->items().size()), 1,
               "one interface declaration");
    require(has_location(*declarations, first, {1, 7}),
            "interface declaration found");

    // asking on the interface name itself returns its implementations
    send_request(srv, 4, "textDocument/implementation",
                 position_params(first, {0, 10}));
    json_value from_type = response_with_id(srv, 4);
    require_eq(static_cast<std::int64_t>(
                   from_type.find("result")->items().size()),
               3, "interface name returns all implementations");

    // an identifier with no implementations returns an empty array
    send_request(srv, 5, "textDocument/implementation",
                 position_params(first, {8, 7}));
    json_value none = response_with_id(srv, 5);
    require_eq(static_cast<std::int64_t>(none.find("result")->items().size()), 0,
               "plain identifiers have no implementations");
}
