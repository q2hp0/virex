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
    require(json_value::parse(body, out, error), "code lens output is json");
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
    require(false, "code lens response was not produced");
    return json_value::make_null();
}

void open_document(server& srv, const std::string& uri,
                   const std::string& text) {
    json_value td = json_value::make_object();
    td.set("uri", json_value::make_string(uri));
    td.set("languageId", json_value::make_string("virex"));
    td.set("version", json_value::make_number(1));
    td.set("text", json_value::make_string(text));
    json_value params = json_value::make_object();
    params.set("textDocument", std::move(td));
    send_notification(srv, "textDocument/didOpen", std::move(params));
}

json_value document_params(const std::string& uri) {
    json_value td = json_value::make_object();
    td.set("uri", json_value::make_string(uri));
    json_value params = json_value::make_object();
    params.set("textDocument", std::move(td));
    return params;
}

const json_value* lens_with_title(const json_value& lenses,
                                  const std::string& title) {
    for (const json_value& lens : lenses.items()) {
        const json_value* found = lens.find("title");
        if (found != nullptr && found->is_string() &&
            found->as_string() == title) {
            return &lens;
        }
    }
    return nullptr;
}

} // namespace

void test_lsp_code_lens() {
    server srv;
    const std::string first = "file:///tmp/code_lens_one.vx";
    const std::string second = "file:///tmp/code_lens_two.vx";
    const std::string first_text =
        "fn helper() {\n"
        "    return 1;\n"
        "}\n"
        "\n"
        "fn main() {\n"
        "    println(helper());\n"
        "}\n";
    const std::string second_text =
        "import \"code_lens_one.vx\";\n"
        "\n"
        "fn other() {\n"
        "    println(helper());\n"
        "}\n";

    send_request(srv, 1, "initialize", json_value::make_object());
    json_value init = response_with_id(srv, 1);
    const json_value* provider =
        init.find("result")->find("capabilities")->find("codeLensProvider");
    require(provider != nullptr && provider->is_object(),
            "initialize advertises code lens support");
    const json_value* resolve = provider->find("resolveProvider");
    require(resolve != nullptr && resolve->is_bool() && !resolve->as_bool(),
            "code lens does not need a resolve round trip");
    send_notification(srv, "initialized", json_value::make_object());
    open_document(srv, first, first_text);
    open_document(srv, second, second_text);
    parse_outbox(srv);

    send_request(srv, 2, "textDocument/codeLens", document_params(first));
    json_value response = response_with_id(srv, 2);
    const json_value* lenses = response.find("result");
    require(lenses != nullptr && lenses->is_array(),
            "code lens result is an array");
    require_eq(static_cast<std::int64_t>(lenses->items().size()), 2,
               "one lens per module level function in the first buffer");

    const json_value* helper = lens_with_title(*lenses, "3 uses");
    require(helper != nullptr, "helper counts uses across open buffers");
    require(helper->find("command") == nullptr,
            "lenses show information without a fake command");
    const json_value* helper_range = helper->find("range");
    require(helper_range != nullptr &&
                helper_range->find("start")->find("line")->as_number() == 0.0,
            "helper lens sits on its declaration");
    require(lens_with_title(*lenses, "1 use") != nullptr,
            "main lens reports only its declaration");
}
