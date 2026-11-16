#include "test_harness.h"

#include "common/json_writer.h"
#include "lsp/document.h"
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
    require(json_value::parse(body, out, error), "server output is json");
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
        if (found != nullptr && found->is_number() &&
            found->as_number() == id) {
            return message;
        }
    }
    require(false, "response was not produced");
    return json_value::make_null();
}

json_value notification_with_method(server& srv, const std::string& method) {
    for (json_value& message : parse_outbox(srv)) {
        const json_value* found = message.find("method");
        if (found != nullptr && found->is_string() &&
            found->as_string() == method) {
            return message;
        }
    }
    require(false, "notification was not produced");
    return json_value::make_null();
}

json_value text_document(const std::string& uri) {
    json_value out = json_value::make_object();
    out.set("uri", json_value::make_string(uri));
    return out;
}

json_value position_params(const std::string& uri, const text_position& pos,
                           json_value extra = json_value::make_object()) {
    json_value params = std::move(extra);
    params.set("textDocument", text_document(uri));
    params.set("position", position_to_json(pos));
    return params;
}

json_value document_params(const std::string& uri) {
    json_value params = json_value::make_object();
    params.set("textDocument", text_document(uri));
    return params;
}

std::size_t item_count(const json_value& message) {
    const json_value* result = message.find("result");
    require(result != nullptr, "response has a result");
    if (result->is_array()) {
        return result->items().size();
    }
    const json_value* items = result->find("items");
    if (items != nullptr && items->is_array()) {
        return items->items().size();
    }
    return 0;
}

bool array_has_name(const json_value& result, const std::string& name) {
    if (!result.is_array()) {
        return false;
    }
    for (const json_value& item : result.items()) {
        const json_value* label = item.find("name");
        if (label != nullptr && label->is_string() &&
            label->as_string() == name) {
            return true;
        }
    }
    return false;
}

bool completion_has(const json_value& message, const std::string& name) {
    const json_value* result = message.find("result");
    if (result == nullptr) {
        return false;
    }
    const json_value* items = result->find("items");
    if (items == nullptr || !items->is_array()) {
        return false;
    }
    for (const json_value& item : items->items()) {
        const json_value* label = item.find("label");
        if (label != nullptr && label->is_string() &&
            label->as_string() == name) {
            return true;
        }
    }
    return false;
}

void send_open(server& srv, const std::string& uri, const std::string& text,
               long long version) {
    json_value td = text_document(uri);
    td.set("languageId", json_value::make_string("virex"));
    td.set("version", json_value::make_number(static_cast<double>(version)));
    td.set("text", json_value::make_string(text));
    json_value params = json_value::make_object();
    params.set("textDocument", std::move(td));
    send_notification(srv, "textDocument/didOpen", std::move(params));
}

void send_change(server& srv, const std::string& uri, const std::string& text,
                 long long version) {
    json_value td = text_document(uri);
    td.set("version", json_value::make_number(static_cast<double>(version)));
    json_value change = json_value::make_object();
    change.set("text", json_value::make_string(text));
    json_value changes = json_value::make_array();
    changes.push(std::move(change));
    json_value params = json_value::make_object();
    params.set("textDocument", std::move(td));
    params.set("contentChanges", std::move(changes));
    send_notification(srv, "textDocument/didChange", std::move(params));
}

} // namespace

void test_lsp_server() {
    const std::string uri = "file:///tmp/virex_lsp.vx";
    const std::string source =
        "fn helper(n) { return n + 1; }\n"
        "fn main() { let value = helper(1); return value; }\n";
    const document positions(uri, source, 1);

    server srv;

    send_request(srv, 1, "initialize", json_value::make_object());
    json_value initialized = response_with_id(srv, 1);
    const json_value* result = initialized.find("result");
    require(result != nullptr, "initialize returns a result");
    require(result->find("capabilities")->find("hoverProvider")->as_bool(),
            "hover is advertised");
    require(result->find("capabilities")->find("definitionProvider")->as_bool(),
            "definition is advertised");
    require(result->find("serverInfo")->find("name")->as_string() == "virex",
            "server name is virex");

    send_notification(srv, "initialized", json_value::make_object());
    require(srv.take_outbox().empty(), "initialized is silent");

    send_open(srv, uri, source, 1);
    json_value opened =
        notification_with_method(srv, "textDocument/publishDiagnostics");
    require_eq(static_cast<std::int64_t>(
                   opened.find("params")
                       ->find("diagnostics")
                       ->items()
                       .size()),
               0, "valid source has no diagnostics");

    const std::size_t call_offset = source.find("helper(1)");
    const text_position call_position = positions.position_at(call_offset);

    send_request(srv, 2, "textDocument/hover",
                 position_params(uri, call_position));
    json_value hovered = response_with_id(srv, 2);
    require(!hovered.find("result")->is_null(), "hover finds the function");
    require_str(hovered.find("result")
                    ->find("contents")
                    ->find("kind")
                    ->as_string(),
                "markdown", "hover uses markdown");
    require(hovered.find("result")
                ->find("contents")
                ->find("value")
                ->as_string()
                .find("fn helper(n)") != std::string::npos,
            "hover shows the declaration");

    send_request(srv, 3, "textDocument/definition",
                 position_params(uri, call_position));
    json_value defined = response_with_id(srv, 3);
    const json_value* location = defined.find("result");
    require(location != nullptr && !location->is_null(),
            "definition returns a location");
    text_range definition_range;
    require(range_from_json(*location->find("range"), definition_range),
            "definition range parses");
    require_eq(static_cast<std::int64_t>(definition_range.start.line), 0,
               "definition points at the first line");
    require_eq(static_cast<std::int64_t>(definition_range.start.character), 3,
               "definition points at the function name");

    json_value empty_prefix = json_value::make_object();
    send_request(srv, 4, "textDocument/completion",
                 position_params(uri, text_position{1, 0}, empty_prefix));
    json_value completed = response_with_id(srv, 4);
    require(completion_has(completed, "helper"),
            "completion contains the local function");
    require(completion_has(completed, "value"),
            "completion contains the local variable");
    require(completion_has(completed, "http_get"),
            "completion contains natives");

    send_request(srv, 5, "textDocument/documentSymbol",
                 document_params(uri));
    json_value symbols = response_with_id(srv, 5);
    require(array_has_name(*symbols.find("result"), "helper"),
            "document symbols contain helper");
    require(array_has_name(*symbols.find("result"), "main"),
            "document symbols contain main");

    json_value references_params = position_params(
        uri, call_position,
        [&] {
            json_value context = json_value::make_object();
            context.set("includeDeclaration", json_value::make_bool(true));
            json_value extra = json_value::make_object();
            extra.set("context", std::move(context));
            return extra;
        }());
    send_request(srv, 6, "textDocument/references", references_params);
    json_value references = response_with_id(srv, 6);
    require_eq(static_cast<std::int64_t>(item_count(references)), 2,
               "references include the declaration and the call");

    send_request(srv, 7, "textDocument/documentHighlight",
                 position_params(uri, call_position));
    json_value highlights = response_with_id(srv, 7);
    require_eq(static_cast<std::int64_t>(item_count(highlights)), 2,
               "both occurrences are highlighted");

    json_value workspace_params = json_value::make_object();
    workspace_params.set("query", json_value::make_string("help"));
    send_request(srv, 8, "workspace/symbol", workspace_params);
    json_value workspace = response_with_id(srv, 8);
    require_eq(static_cast<std::int64_t>(item_count(workspace)), 1,
               "workspace search finds one declaration");
    require(array_has_name(*workspace.find("result"), "helper"),
            "workspace search returns helper");

    send_request(srv, 9, "textDocument/unknownMethod",
                 json_value::make_object());
    json_value unknown = response_with_id(srv, 9);
    require_eq(static_cast<std::int64_t>(
                   unknown.find("error")->find("code")->as_number()),
               -32601, "unknown methods return method not found");

    srv.handle_message("{");
    const std::vector<json_value> parse_failure = parse_outbox(srv);
    require_eq(static_cast<std::int64_t>(parse_failure.size()), 1,
               "invalid json produces one response");
    require_eq(static_cast<std::int64_t>(parse_failure.front()
                                             .find("error")
                                             ->find("code")
                                             ->as_number()),
               -32700, "invalid json returns a parse error");

    send_change(srv, uri, "fn main( {\n", 2);
    json_value changed =
        notification_with_method(srv, "textDocument/publishDiagnostics");
    require(changed.find("params")->find("diagnostics")->items().size() >= 1,
            "a syntax error publishes a diagnostic");
    require_eq(static_cast<std::int64_t>(
                   changed.find("params")->find("version")->as_number()),
               2, "diagnostics carry the document version");

    send_change(srv, uri, source, 3);
    json_value repaired =
        notification_with_method(srv, "textDocument/publishDiagnostics");
    require_eq(static_cast<std::int64_t>(
                   repaired.find("params")
                       ->find("diagnostics")
                       ->items()
                       .size()),
               0, "fixing the buffer clears diagnostics");

    send_request(srv, 10, "textDocument/hover",
                 position_params(uri, call_position));
    require(!response_with_id(srv, 10).find("result")->is_null(),
            "hover survives a didChange");

    send_notification(srv, "textDocument/didClose", document_params(uri));
    json_value closed =
        notification_with_method(srv, "textDocument/publishDiagnostics");
    require_eq(static_cast<std::int64_t>(
                   closed.find("params")->find("diagnostics")->items().size()),
               0, "closing publishes empty diagnostics");

    send_request(srv, 11, "textDocument/hover",
                 position_params(uri, call_position));
    require(response_with_id(srv, 11).find("result")->is_null(),
            "hover on a closed document is null");

    send_request(srv, 12, "shutdown", json_value::make_object());
    json_value shutdown = response_with_id(srv, 12);
    require(shutdown.find("result")->is_null(), "shutdown returns null");
    require(srv.shutdown_requested(), "server remembers the shutdown");

    send_request(srv, 13, "textDocument/hover",
                 position_params(uri, call_position));
    json_value after_shutdown = response_with_id(srv, 13);
    require_eq(static_cast<std::int64_t>(
                   after_shutdown.find("error")->find("code")->as_number()),
               -32600, "requests after shutdown are refused");

    json_value exit_request = json_value::make_object();
    exit_request.set("jsonrpc", json_value::make_string("2.0"));
    exit_request.set("method", json_value::make_string("exit"));
    srv.handle_message(exit_request.dump(0));
    require(srv.exit_requested(), "exit ends the server loop");
    require(srv.take_outbox().empty(), "exit produces no response");
}
