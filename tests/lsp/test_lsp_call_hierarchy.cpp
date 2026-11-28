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
    require(json_value::parse(body, out, error), "call hierarchy output is json");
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
    require(false, "call hierarchy response was not produced");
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

json_value document_params(const std::string& uri, const text_position& pos) {
    json_value td = json_value::make_object();
    td.set("uri", json_value::make_string(uri));
    json_value params = json_value::make_object();
    params.set("textDocument", std::move(td));
    params.set("position", position_to_json(pos));
    return params;
}

json_value item_params(const json_value& item) {
    json_value params = json_value::make_object();
    params.set("item", item);
    return params;
}

} // namespace

void test_lsp_call_hierarchy() {
    server srv;
    const std::string first = "file:///tmp/calls.vx";
    const std::string second = "file:///tmp/caller.vx";
    const std::string source =
        "fn helper(a) {\n"
        "    return a + 1;\n"
        "}\n"
        "\n"
        "fn main() {\n"
        "    let x = helper(2);\n"
        "    return helper(x);\n"
        "}\n";
    const std::string caller =
        "fn other() {\n"
        "    return helper(3);\n"
        "}\n";

    send_request(srv, 1, "initialize", json_value::make_object());
    json_value init = response_with_id(srv, 1);
    const json_value* caps = init.find("result")->find("capabilities");
    require(caps != nullptr && caps->find("callHierarchyProvider") != nullptr,
            "call hierarchy capability");

    send_notification(srv, "initialized", json_value::make_object());
    send_notification(srv, "textDocument/didOpen", open_params(first, source));
    send_notification(srv, "textDocument/didOpen", open_params(second, caller));
    parse_outbox(srv); // diagnostics for both buffers

    // prepare on the callee name
    send_request(srv, 2, "textDocument/prepareCallHierarchy",
                 document_params(first, {0, 4}));
    json_value prepared = response_with_id(srv, 2);
    const json_value* item = prepared.find("result");
    require(item != nullptr && item->is_object(), "prepare returns an item");
    require_str(item->find("name")->as_string(), "helper", "prepared name");
    require(item->find("range") != nullptr && item->find("selectionRange") != nullptr,
            "prepared ranges");

    // incoming edges span both open buffers and group call sites by caller
    send_request(srv, 3, "callHierarchy/incomingCalls", item_params(*item));
    json_value incoming = response_with_id(srv, 3);
    const json_value* calls = incoming.find("result");
    require(calls != nullptr && calls->is_array(), "incoming result is an array");
    require_eq(static_cast<std::int64_t>(calls->items().size()), 2,
               "two distinct callers");
    std::int64_t main_sites = 0;
    std::int64_t other_sites = 0;
    for (const json_value& call : calls->items()) {
        const std::string name = call.find("name")->as_string();
        const std::size_t sites = call.find("fromRanges")->items().size();
        if (name == "main") {
            main_sites = static_cast<std::int64_t>(sites);
        }
        if (name == "other") {
            other_sites = static_cast<std::int64_t>(sites);
        }
    }
    require_eq(main_sites, 2, "two call sites in main");
    require_eq(other_sites, 1, "one call site in the other buffer");

    // prepare on the caller and list outgoing edges
    send_request(srv, 4, "textDocument/prepareCallHierarchy",
                 document_params(first, {4, 4}));
    json_value caller_prepared = response_with_id(srv, 4);
    const json_value* caller_item = caller_prepared.find("result");
    require(caller_item != nullptr && caller_item->is_object(),
            "prepare returns the main item");
    require_str(caller_item->find("name")->as_string(), "main",
                "prepared caller name");

    send_request(srv, 5, "callHierarchy/outgoingCalls", item_params(*caller_item));
    json_value outgoing = response_with_id(srv, 5);
    const json_value* edges = outgoing.find("result");
    require(edges != nullptr && edges->is_array(), "outgoing result is an array");
    require_eq(static_cast<std::int64_t>(edges->items().size()), 1,
               "one distinct callee");
    require_str(edges->items()[0].find("name")->as_string(), "helper",
                "outgoing callee name");
    require_eq(static_cast<std::int64_t>(
                   edges->items()[0].find("fromRanges")->items().size()),
               2, "two outgoing call sites");

    // a word that is not callable and an unknown uri stay honest
    send_request(srv, 6, "textDocument/prepareCallHierarchy",
                 document_params(first, {5, 9}));
    json_value unknown = response_with_id(srv, 6);
    require(unknown.find("result")->is_null(), "non callable prepares null");

    json_value missing = json_value::make_object();
    json_value fake = json_value::make_object();
    fake.set("name", json_value::make_string("helper"));
    fake.set("uri", json_value::make_string("file:///tmp/missing.vx"));
    missing.set("item", std::move(fake));
    send_request(srv, 7, "callHierarchy/incomingCalls", std::move(missing));
    json_value no_open = response_with_id(srv, 7);
    require_eq(static_cast<std::int64_t>(
                   no_open.find("result")->items().size()),
               0, "unknown buffers return no edges");
}
