#include "test_harness.h"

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
    for (const std::string& body : srv.take_outbox()) out.push_back(parse_body(body));
    return out;
}

void send_request(server& srv, double id, const std::string& method, json_value params) {
    json_value request = json_value::make_object();
    request.set("jsonrpc", json_value::make_string("2.0"));
    request.set("id", json_value::make_number(id));
    request.set("method", json_value::make_string(method));
    request.set("params", std::move(params));
    srv.handle_message(request.dump(0));
}

void send_notification(server& srv, const std::string& method, json_value params) {
    json_value request = json_value::make_object();
    request.set("jsonrpc", json_value::make_string("2.0"));
    request.set("method", json_value::make_string(method));
    request.set("params", std::move(params));
    srv.handle_message(request.dump(0));
}

json_value response_with_id(server& srv, double id) {
    for (json_value& message : parse_outbox(srv)) {
        const json_value* found = message.find("id");
        if (found != nullptr && found->is_number() && found->as_number() == id) return message;
    }
    require(false, "response was not produced");
    return json_value::make_null();
}

json_value text_document(const std::string& uri) {
    json_value out = json_value::make_object();
    out.set("uri", json_value::make_string(uri));
    return out;
}

json_value position_params(const std::string& uri, const text_position& pos) {
    json_value params = json_value::make_object();
    params.set("textDocument", text_document(uri));
    params.set("position", position_to_json(pos));
    return params;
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

} // namespace

void test_lsp_features() {
    server srv;
    const std::string uri = "file:///tmp/test.vx";
    const std::string src =
        "fn add(a, b) {\n"
        "    return a + b;\n"
        "}\n"
        "\n"
        "fn main() {\n"
        "    let x = add(1, 2);\n"
        "    print(x);\n"
        "}\n";

    send_request(srv, 1, "initialize", json_value::make_object());
    json_value init = response_with_id(srv, 1);
    const json_value* caps = init.find("result")->find("capabilities");
    require(caps != nullptr, "initialize has capabilities");
    const json_value* semantic_caps = caps->find("semanticTokensProvider");
    require(semantic_caps != nullptr && semantic_caps->is_object() &&
                semantic_caps->find("range") != nullptr,
            "semantic tokens full and range capability");
    require(caps->find("renameProvider") != nullptr, "rename capability");
    require(caps->find("signatureHelpProvider") != nullptr, "signature help capability");
    require(caps->find("documentFormattingProvider") != nullptr, "formatting capability");
    require(caps->find("foldingRangeProvider") != nullptr, "folding range capability");
    const json_value* link_caps = caps->find("documentLinkProvider");
    require(link_caps != nullptr && link_caps->is_object(), "document link capability");
    require(caps->find("selectionRangeProvider") != nullptr, "selection range capability");
    require(caps->find("inlayHintProvider") != nullptr, "inlay hint capability");
    require(caps->find("codeActionProvider") != nullptr, "code action capability");

    send_notification(srv, "initialized", json_value::make_object());
    send_notification(srv, "textDocument/didOpen", open_params(uri, src));
    parse_outbox(srv); // diagnostics

    // semantic tokens
    {
        json_value params = json_value::make_object();
        params.set("textDocument", text_document(uri));
        send_request(srv, 2, "textDocument/semanticTokens/full", std::move(params));
        json_value resp = response_with_id(srv, 2);
        const json_value* data = resp.find("result")->find("data");
        require(data != nullptr && data->is_array(), "semantic tokens data array");
        require(data->items().size() > 0, "semantic tokens not empty");
        require(data->items().size() % 5 == 0, "semantic tokens multiple of 5");

        json_value range_params = json_value::make_object();
        range_params.set("textDocument", text_document(uri));
        json_value range = json_value::make_object();
        range.set("start", position_to_json({5, 0}));
        range.set("end", position_to_json({7, 0}));
        range_params.set("range", std::move(range));
        send_request(srv, 17, "textDocument/semanticTokens/range",
                     std::move(range_params));
        json_value range_resp = response_with_id(srv, 17);
        const json_value* range_data = range_resp.find("result")->find("data");
        require(range_data != nullptr && range_data->is_array() &&
                    range_data->items().size() > 0 &&
                    range_data->items().size() % 5 == 0,
                "semantic tokens range returns encoded tuples");
        std::size_t line = 0;
        std::size_t start = 0;
        for (std::size_t i = 0; i < range_data->items().size(); i += 5) {
            const std::size_t delta_line =
                static_cast<std::size_t>(range_data->items()[i].as_number());
            const std::size_t delta_start =
                static_cast<std::size_t>(range_data->items()[i + 1].as_number());
            line += delta_line;
            start = delta_line == 0 ? start + delta_start : delta_start;
            require(line >= 5 && line <= 6,
                    "semantic tokens stay inside the requested range");
        }
    }

    // prepare rename on 'add'
    {
        send_request(srv, 3, "textDocument/prepareRename", position_params(uri, {0, 3}));
        json_value resp = response_with_id(srv, 3);
        const json_value* result = resp.find("result");
        require(result != nullptr && result->is_object(), "prepareRename returns object");
        require(result->find("placeholder") != nullptr, "prepareRename has placeholder");
    }

    // rename 'add' -> 'sum'
    {
        json_value params = position_params(uri, {0, 3});
        params.set("newName", json_value::make_string("sum"));
        send_request(srv, 4, "textDocument/rename", std::move(params));
        json_value resp = response_with_id(srv, 4);
        const json_value* changes = resp.find("result")->find("changes");
        require(changes != nullptr && changes->is_object(), "rename has changes");
        const json_value* edits = changes->find(uri);
        require(edits != nullptr && edits->is_array(), "rename has edits for uri");
        require(edits->items().size() >= 2, "rename edits declaration and call");
    }

    // signature help at add(1, 2) inside main
    {
        // position inside "add(1, 2)" - on '1'
        send_request(srv, 5, "textDocument/signatureHelp", position_params(uri, {5, 16}));
        json_value resp = response_with_id(srv, 5);
        const json_value* result = resp.find("result");
        require(result != nullptr && result->is_object(), "signature help returns object");
        const json_value* sigs = result->find("signatures");
        require(sigs != nullptr && sigs->is_array() && !sigs->items().empty(), "signature help has signatures");
    }

    // default expressions can contain commas; signature help must still see
    // one parameter for the map default and one for the required argument
    {
        const std::string uri4 = "file:///tmp/defaults.vx";
        const std::string src4 =
            "fn pick(a, opts = {\"x\": 1, \"y\": 2}) {\n"
            "    return a;\n"
            "}\n"
            "\n"
            "fn main() {\n"
            "    pick(1);\n"
            "}\n";
        send_notification(srv, "textDocument/didOpen", open_params(uri4, src4));
        parse_outbox(srv);
        send_request(srv, 9, "textDocument/signatureHelp", position_params(uri4, {5, 9}));
        json_value resp = response_with_id(srv, 9);
        const json_value* result = resp.find("result");
        require(result != nullptr && result->is_object(), "signature help for defaults");
        const json_value* sigs = result->find("signatures");
        require(sigs != nullptr && sigs->is_array() && !sigs->items().empty(),
                "defaulted function has a signature");
        const json_value* params = sigs->items()[0].find("parameters");
        require(params != nullptr && params->is_array() && params->items().size() == 2,
                "map literal commas do not add parameters");
    }

    // formatting
    {
        const std::string messy = "fn main(){\nprint(1);\n}\n";
        const std::string uri2 = "file:///tmp/fmt.vx";
        send_notification(srv, "textDocument/didOpen", open_params(uri2, messy));
        parse_outbox(srv);
        json_value params = json_value::make_object();
        params.set("textDocument", text_document(uri2));
        json_value opts = json_value::make_object();
        opts.set("tabSize", json_value::make_number(4));
        opts.set("insertSpaces", json_value::make_bool(true));
        params.set("options", std::move(opts));
        send_request(srv, 6, "textDocument/formatting", std::move(params));
        json_value resp = response_with_id(srv, 6);
        const json_value* result = resp.find("result");
        require(result != nullptr && result->is_array(), "formatting returns array");
        require(!result->items().empty(), "formatting produces edits for messy code");
        const json_value* edit = &result->items()[0];
        const json_value* new_text = edit->find("newText");
        require(new_text != nullptr && new_text->is_string(), "formatting edit has newText");
        require(new_text->as_string().find("    print(1);") != std::string::npos,
                "formatting indents body");
    }

    // folding ranges cover brace blocks and runs of line comments
    {
        const std::string uri5 = "file:///tmp/fold.vx";
        const std::string fold_src =
            "// header one\n"
            "// header two\n"
            "fn main() {\n"
            "    let s = \"{ not a block }\"; // } in comment\n"
            "    if (true) {\n"
            "        print(s);\n"
            "    }\n"
            "}\n"
            "# note one\n"
            "# note two\n";
        send_notification(srv, "textDocument/didOpen", open_params(uri5, fold_src));
        parse_outbox(srv);
        json_value params = json_value::make_object();
        params.set("textDocument", text_document(uri5));
        send_request(srv, 10, "textDocument/foldingRange", std::move(params));
        json_value resp = response_with_id(srv, 10);
        const json_value* result = resp.find("result");
        require(result != nullptr && result->is_array(), "folding request returns array");
        require(result->items().size() == 4, "folding finds both comment runs and both blocks");

        auto number = [](const json_value& value, const char* key) {
            const json_value* found = value.find(key);
            return found != nullptr && found->is_number() ? found->as_number() : -1.0;
        };
        auto check = [&](std::size_t index, double start_line,
                         double start_character, double end_line,
                         double end_character, const char* kind,
                         const char* message) {
            const json_value& item = result->items()[index];
            const json_value* found_kind = item.find("kind");
            require(number(item, "startLine") == start_line &&
                        number(item, "startCharacter") == start_character &&
                        number(item, "endLine") == end_line &&
                        number(item, "endCharacter") == end_character &&
                        found_kind != nullptr && found_kind->is_string() &&
                        found_kind->as_string() == kind,
                    message);
        };
        check(0, 0, 0, 1, 13, "comment", "folding folds the slash comment run");
        check(1, 2, 10, 7, 1, "region", "folding folds the outer function block");
        check(2, 4, 14, 6, 5, "region", "folding folds the nested if block");
        check(3, 8, 0, 9, 10, "comment", "folding folds the hash comment run");
    }

    // import paths become document links
    {
        const std::string uri6 = "file:///workspace/main.vx";
        const std::string link_src =
            "// import \"skipped.vx\";\n"
            "import \"lib/foo.vx\";\n"
            "let s = \"import \\\"nope.vx\\\"\";\n"
            "import \"../shared/bar.vx\";\n"
            "# import \"also-skipped.vx\";\n";
        send_notification(srv, "textDocument/didOpen", open_params(uri6, link_src));
        parse_outbox(srv);
        json_value params = json_value::make_object();
        params.set("textDocument", text_document(uri6));
        send_request(srv, 11, "textDocument/documentLink", std::move(params));
        json_value resp = response_with_id(srv, 11);
        const json_value* result = resp.find("result");
        require(result != nullptr && result->is_array(), "document link request returns array");
        require(result->items().size() == 2, "only real imports become links");

        auto check_link = [&](std::size_t index, double line, double begin_char,
                              double end_char, const char* target,
                              const char* message) {
            const json_value& item = result->items()[index];
            const json_value* range = item.find("range");
            const json_value* start = range != nullptr ? range->find("start") : nullptr;
            const json_value* end = range != nullptr ? range->find("end") : nullptr;
            const json_value* found_target = item.find("target");
            auto number = [](const json_value* object, const char* key) {
                return object != nullptr && object->find(key) != nullptr &&
                               object->find(key)->is_number()
                           ? object->find(key)->as_number()
                           : -1.0;
            };
            require(number(start, "line") == line &&
                        number(start, "character") == begin_char &&
                        number(end, "line") == line &&
                        number(end, "character") == end_char &&
                        found_target != nullptr && found_target->is_string() &&
                        found_target->as_string() == target,
                    message);
        };
        check_link(0, 1, 8, 18, "file:///workspace/lib/foo.vx",
                   "document link points at a sibling import");
        check_link(1, 3, 8, 24, "file:///shared/bar.vx",
                   "document link normalizes parent segments");
    }

    // selection ranges expand from the word to the call, line and document
    {
        const std::string uri7 = "file:///tmp/select.vx";
        const std::string sel_src =
            "fn add(a, b) {\n"
            "    return a + b;\n"
            "}\n"
            "\n"
            "fn main() {\n"
            "    let x = add(1, 2);\n"
            "}\n";
        send_notification(srv, "textDocument/didOpen", open_params(uri7, sel_src));
        parse_outbox(srv);
        json_value params = json_value::make_object();
        params.set("textDocument", text_document(uri7));
        json_value positions = json_value::make_array();
        positions.push(position_to_json({5, 16}));
        positions.push(position_to_json({0, 3}));
        params.set("positions", std::move(positions));
        send_request(srv, 12, "textDocument/selectionRange", std::move(params));
        json_value resp = response_with_id(srv, 12);
        const json_value* result = resp.find("result");
        require(result != nullptr && result->is_array() && result->items().size() == 2,
                "selection range returns one chain per position");

        const json_value* first = &result->items()[0];
        std::vector<const json_value*> chain;
        while (first != nullptr && first->is_object()) {
            chain.push_back(first);
            first = first->find("parent");
        }
        require(chain.size() == 4, "selection range walks word, call, line and document");
        auto number = [](const json_value* range, const char* side, const char* key) {
            const json_value* corner = range != nullptr ? range->find(side) : nullptr;
            return corner != nullptr && corner->find(key) != nullptr &&
                           corner->find(key)->is_number()
                       ? corner->find(key)->as_number()
                       : -1.0;
        };
        auto is_range = [&](const json_value* node, double sl, double sc,
                            double el, double ec) {
            const json_value* range = node->find("range");
            return number(range, "start", "line") == sl &&
                   number(range, "start", "character") == sc &&
                   number(range, "end", "line") == el &&
                   number(range, "end", "character") == ec;
        };
        require(is_range(chain[0], 5, 16, 5, 17), "innermost selection is the argument");
        require(is_range(chain[1], 5, 15, 5, 21), "next selection is the call");
        require(is_range(chain[2], 5, 0, 5, 22), "next selection is the line");

        // a position inside a string starts at the whole literal, not a word
        const std::string uri8 = "file:///tmp/select_string.vx";
        send_notification(srv, "textDocument/didOpen",
                          open_params(uri8, "let s = \"hello\";\n"));
        parse_outbox(srv);
        json_value string_params = json_value::make_object();
        string_params.set("textDocument", text_document(uri8));
        json_value string_positions = json_value::make_array();
        string_positions.push(position_to_json({0, 10}));
        string_params.set("positions", std::move(string_positions));
        send_request(srv, 13, "textDocument/selectionRange", std::move(string_params));
        json_value string_resp = response_with_id(srv, 13);
        const json_value* string_result = string_resp.find("result");
        require(string_result != nullptr && string_result->is_array() &&
                    !string_result->items().empty(),
                "selection range for a string position");
        const json_value* string_chain = &string_result->items()[0];
        std::vector<const json_value*> string_links;
        while (string_chain != nullptr && string_chain->is_object()) {
            string_links.push_back(string_chain);
            string_chain = string_chain->find("parent");
        }
        require(string_links.size() == 3, "string selection skips the word layer");
        require(is_range(string_links[0], 0, 8, 0, 15),
                "string selection starts at the whole literal");
    }

    // inlay hints name the arguments at user-defined call sites
    {
        const std::string uri9 = "file:///tmp/hints.vx";
        const std::string hint_src =
            "fn add(a, b) {\n"
            "    return a + b;\n"
            "}\n"
            "\n"
            "fn main() {\n"
            "    let x = add(1, 2);\n"
            "}\n";
        send_notification(srv, "textDocument/didOpen", open_params(uri9, hint_src));
        parse_outbox(srv);
        json_value params = json_value::make_object();
        params.set("textDocument", text_document(uri9));
        json_value range = json_value::make_object();
        range.set("start", position_to_json({5, 0}));
        range.set("end", position_to_json({6, 0}));
        params.set("range", std::move(range));
        send_request(srv, 14, "textDocument/inlayHint", std::move(params));
        json_value resp = response_with_id(srv, 14);
        const json_value* result = resp.find("result");
        require(result != nullptr && result->is_array() && result->items().size() == 2,
                "inlay hint request returns one hint per argument");

        auto number = [](const json_value* object, const char* key) {
            return object != nullptr && object->find(key) != nullptr &&
                           object->find(key)->is_number()
                       ? object->find(key)->as_number()
                       : -1.0;
        };
        for (std::size_t i = 0; i < result->items().size(); ++i) {
            const json_value& hint = result->items()[i];
            const json_value* position = hint.find("position");
            const json_value* label = hint.find("label");
            require(label != nullptr && label->is_string() &&
                        label->as_string() == (i == 0 ? "a: " : "b: "),
                    "inlay hint uses the declared parameter name");
            require(number(position, "line") == 5 &&
                        number(position, "character") == (i == 0 ? 16 : 19) &&
                        number(&hint, "kind") == 2,
                    "inlay hint sits before its argument");
        }

        json_value outside = json_value::make_object();
        outside.set("textDocument", text_document(uri9));
        json_value empty_range = json_value::make_object();
        empty_range.set("start", position_to_json({0, 0}));
        empty_range.set("end", position_to_json({4, 0}));
        outside.set("range", std::move(empty_range));
        send_request(srv, 15, "textDocument/inlayHint", std::move(outside));
        json_value empty_resp = response_with_id(srv, 15);
        const json_value* empty_result = empty_resp.find("result");
        require(empty_result != nullptr && empty_result->is_array() &&
                    empty_result->items().empty(),
                "inlay hints respect the requested range");
    }

    // code actions rewrite only local var bindings that never change later
    {
        const std::string uri10 = "file:///tmp/actions.vx";
        const std::string action_src =
            "fn main() {\n"
            "    var a = 1;\n"
            "    var b = 2;\n"
            "    b = 3;\n"
            "    println(a + b);\n"
            "}\n";
        send_notification(srv, "textDocument/didOpen",
                          open_params(uri10, action_src));
        parse_outbox(srv);
        json_value params = json_value::make_object();
        params.set("textDocument", text_document(uri10));
        json_value range = json_value::make_object();
        range.set("start", position_to_json({1, 0}));
        range.set("end", position_to_json({5, 0}));
        params.set("range", std::move(range));
        send_request(srv, 16, "textDocument/codeAction", std::move(params));
        json_value resp = response_with_id(srv, 16);
        const json_value* result = resp.find("result");
        require(result != nullptr && result->is_array() &&
                    result->items().size() == 1,
                "code action skips the binding assigned later");

        const json_value& action = result->items()[0];
        const json_value* title = action.find("title");
        const json_value* kind = action.find("kind");
        require(title != nullptr && title->is_string() &&
                    title->as_string() == "use let for an unchanged binding",
                "code action has a readable title");
        require(kind != nullptr && kind->is_string() &&
                    kind->as_string() == "refactor.rewrite",
                "code action is a refactor");

        const json_value* edit = action.find("edit");
        const json_value* changes =
            edit != nullptr ? edit->find("changes") : nullptr;
        const json_value* edits =
            changes != nullptr ? changes->find(uri10) : nullptr;
        require(edits != nullptr && edits->is_array() &&
                    edits->items().size() == 1,
                "code action edits only the requested document");
        const json_value& replacement = edits->items()[0];
        const json_value* new_text = replacement.find("newText");
        require(new_text != nullptr && new_text->is_string() &&
                    new_text->as_string() == "let",
                "code action replaces var with let");

        auto number = [](const json_value* object, const char* key) {
            return object != nullptr && object->find(key) != nullptr &&
                           object->find(key)->is_number()
                       ? object->find(key)->as_number()
                       : -1.0;
        };
        const json_value* text_range_json = replacement.find("range");
        const json_value* start =
            text_range_json != nullptr ? text_range_json->find("start") : nullptr;
        const json_value* end =
            text_range_json != nullptr ? text_range_json->find("end") : nullptr;
        require(number(start, "line") == 1 && number(start, "character") == 4 &&
                    number(end, "line") == 1 && number(end, "character") == 7,
                "code action replaces only the var keyword");
    }

    // extern fn is a real symbol and signature target
    {
        const std::string uri3 = "file:///tmp/extern.vx";
        const std::string ext_src =
            "extern fn host_add(a: int, b: int): int;\n"
            "\n"
            "fn main() {\n"
            "    let x = host_add(1, 2);\n"
            "    print(x);\n"
            "}\n";
        send_notification(srv, "textDocument/didOpen", open_params(uri3, ext_src));
        parse_outbox(srv);

        json_value params = json_value::make_object();
        params.set("textDocument", text_document(uri3));
        send_request(srv, 7, "textDocument/documentSymbol", std::move(params));
        json_value resp = response_with_id(srv, 7);
        const json_value* symbols = resp.find("result");
        require(symbols != nullptr && symbols->is_array(), "document symbol request returns array");
        bool found = false;
        for (const auto& sym : symbols->items()) {
            const json_value* name = sym.find("name");
            if (name != nullptr && name->is_string() && name->as_string() == "host_add") {
                found = true;
            }
        }
        require(found, "extern fn appears in document symbols");

        send_request(srv, 8, "textDocument/signatureHelp", position_params(uri3, {3, 22}));
        json_value sig_resp = response_with_id(srv, 8);
        const json_value* result = sig_resp.find("result");
        require(result != nullptr && result->is_object(), "signature help for extern fn");
        const json_value* sigs = result->find("signatures");
        require(sigs != nullptr && sigs->is_array() && !sigs->items().empty(),
                "extern fn signature present");
    }
}
