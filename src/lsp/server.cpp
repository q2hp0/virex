#include "lsp/server.h"

#include "lsp/capabilities.h"
#include "lsp/code_action.h"
#include "lsp/completion.h"
#include "lsp/definition.h"
#include "lsp/document_links.h"
#include "lsp/document_symbols.h"
#include "lsp/folding.h"
#include "lsp/formatting.h"
#include "lsp/hover.h"
#include "lsp/inlay_hint.h"
#include "lsp/references.h"
#include "lsp/rename.h"
#include "lsp/selection_range.h"
#include "lsp/semantic_tokens.h"
#include "lsp/signature_help.h"
#include "lsp/transport.h"
#include "lsp/uri.h"
#include "lsp/workspace_symbols.h"

#include <exception>
#include <istream>
#include <ostream>
#include <utility>

namespace virex {
namespace lsp {

namespace {

const json_value* field(const json_value* object, const char* key) {
    if (object == nullptr || !object->is_object()) {
        return nullptr;
    }
    return object->find(key);
}

bool string_field(const json_value* object, const char* key,
                  std::string& out) {
    const json_value* value = field(object, key);
    if (value == nullptr || !value->is_string()) {
        return false;
    }
    out = value->as_string();
    return true;
}

long long version_field(const json_value* object, long long fallback) {
    const json_value* value = field(object, "version");
    if (value == nullptr || !value->is_number()) {
        return fallback;
    }
    return static_cast<long long>(value->as_number());
}

bool text_document_uri(const json_value* params, std::string& uri) {
    return string_field(field(params, "textDocument"), "uri", uri);
}

bool request_offset(const json_value* params, const document& doc,
                    std::size_t& offset) {
    const json_value* position = field(params, "position");
    if (position == nullptr) {
        return false;
    }
    text_position parsed;
    if (!position_from_json(*position, parsed)) {
        return false;
    }
    return doc.offset_at(parsed, offset);
}

} // namespace

server::server(std::ostream* log) : log_(log) {}

void server::push(json_value message) {
    outbox_.push_back(message.dump(0));
}

void server::respond(const json_value& id, json_value result) {
    push(response(id, std::move(result)));
}

void server::respond_error(const json_value& id, int code,
                           const std::string& message) {
    push(error_response(id, code, message));
}

std::vector<std::string> server::take_outbox() {
    std::vector<std::string> out;
    out.swap(outbox_);
    return out;
}

int server::run(std::istream& in, std::ostream& out) {
    while (!exit_) {
        std::string body;
        std::string error;
        if (!read_frame(in, body, error)) {
            if (!error.empty() && log_ != nullptr) {
                *log_ << "lsp: " << error << "\n";
            }
            return error.empty() ? 0 : 1;
        }
        handle_message(body);
        for (const std::string& message : take_outbox()) {
            if (!write_frame(out, message)) {
                return 1;
            }
        }
    }
    return 0;
}

void server::handle_message(const std::string& body) {
    json_value root;
    std::string parse_error;
    if (!json_value::parse(body, root, parse_error)) {
        if (log_ != nullptr) {
            *log_ << "lsp: " << parse_error << "\n";
        }
        respond_error(json_value::make_null(), error_parse,
                      "invalid json: " + parse_error);
        return;
    }
    if (!root.is_object()) {
        respond_error(json_value::make_null(), error_invalid_request,
                      "request must be an object");
        return;
    }

    const json_value* id = root.find("id");
    const json_value* method = root.find("method");
    if (method == nullptr || !method->is_string()) {
        if (id != nullptr) {
            respond_error(*id, error_invalid_request,
                          "request has no method");
        }
        return;
    }
    const std::string name = method->as_string();
    const json_value* params = root.find("params");

    auto dispatch = [&]() {
        if (shutdown_ && name != "exit") {
            if (id != nullptr) {
                respond_error(*id, error_invalid_request,
                              "server is shutting down");
            }
            return;
        }

        if (name == "initialize") {
            handle_initialize(id);
            return;
        }
        if (name == "initialized" || name == "$/setTrace" ||
            name == "$/cancelRequest") {
            return;
        }
        if (name == "shutdown") {
            handle_shutdown(id);
            return;
        }
        if (name == "exit") {
            exit_ = true;
            return;
        }
        if (name == "textDocument/didOpen") {
            handle_did_open(params);
            return;
        }
        if (name == "textDocument/didChange") {
            handle_did_change(params);
            return;
        }
        if (name == "textDocument/didClose") {
            handle_did_close(params);
            return;
        }
        if (name == "textDocument/hover") {
            handle_hover(id, params);
            return;
        }
        if (name == "textDocument/definition") {
            handle_definition(id, params);
            return;
        }
        if (name == "textDocument/completion") {
            handle_completion(id, params);
            return;
        }
        if (name == "textDocument/documentSymbol") {
            handle_document_symbol(id, params);
            return;
        }
        if (name == "textDocument/documentLink") {
            handle_document_link(id, params);
            return;
        }
        if (name == "textDocument/selectionRange") {
            handle_selection_range(id, params);
            return;
        }
        if (name == "textDocument/inlayHint") {
            handle_inlay_hint(id, params);
            return;
        }
        if (name == "textDocument/codeAction") {
            handle_code_action(id, params);
            return;
        }
        if (name == "textDocument/references") {
            handle_references(id, params);
            return;
        }
        if (name == "textDocument/documentHighlight") {
            handle_highlights(id, params);
            return;
        }
        if (name == "workspace/symbol") {
            handle_workspace_symbol(id, params);
            return;
        }
        if (name == "textDocument/prepareRename") {
            handle_prepare_rename(id, params);
            return;
        }
        if (name == "textDocument/rename") {
            handle_rename(id, params);
            return;
        }
        if (name == "textDocument/signatureHelp") {
            handle_signature_help(id, params);
            return;
        }
        if (name == "textDocument/formatting") {
            handle_formatting(id, params);
            return;
        }
        if (name == "textDocument/foldingRange") {
            handle_folding_range(id, params);
            return;
        }
        if (name == "textDocument/semanticTokens/full") {
            handle_semantic_tokens_full(id, params);
            return;
        }
        if (name == "textDocument/semanticTokens/range") {
            handle_semantic_tokens_range(id, params);
            return;
        }

        if (id != nullptr) {
            respond_error(*id, error_method_not_found,
                          "unknown method: " + name);
        }
    };

    // an editor session should survive one broken request. the server has no
    // state that a single failed dispatch cannot leave consistent, so report
    // the failure to the client and keep serving the rest of the session.
    try {
        dispatch();
    } catch (const std::exception& error) {
        if (log_ != nullptr) {
            *log_ << "lsp: " << error.what() << "\n";
        }
        if (id != nullptr) {
            respond_error(*id, error_internal, error.what());
        }
    } catch (...) {
        if (log_ != nullptr) {
            *log_ << "lsp: unknown internal failure\n";
        }
        if (id != nullptr) {
            respond_error(*id, error_internal, "internal server failure");
        }
    }
}

server::open_document* server::find_document(const json_value* params) {
    std::string uri;
    if (!text_document_uri(params, uri)) {
        return nullptr;
    }
    auto found = documents_.find(uri);
    if (found == documents_.end()) {
        return nullptr;
    }
    return &found->second;
}

void server::publish_diagnostics(const open_document& entry) {
    json_value params = json_value::make_object();
    params.set("uri", json_value::make_string(entry.doc.uri()));
    params.set("version",
               json_value::make_number(
                   static_cast<double>(entry.doc.version())));
    params.set("diagnostics",
               diagnostics_to_json(entry.doc, entry.analysis.diagnostics));
    push(notification("textDocument/publishDiagnostics", std::move(params)));
}

void server::publish_empty_diagnostics(const std::string& uri,
                                       long long version) {
    json_value params = json_value::make_object();
    params.set("uri", json_value::make_string(uri));
    params.set("version",
               json_value::make_number(static_cast<double>(version)));
    params.set("diagnostics", json_value::make_array());
    push(notification("textDocument/publishDiagnostics", std::move(params)));
}

void server::handle_initialize(const json_value* id) {
    if (id != nullptr) {
        respond(*id, initialize_result());
    }
}

void server::handle_shutdown(const json_value* id) {
    shutdown_ = true;
    if (id != nullptr) {
        respond(*id, json_value::make_null());
    }
}

void server::handle_did_open(const json_value* params) {
    const json_value* text_document = field(params, "textDocument");
    std::string uri;
    std::string text;
    if (!string_field(text_document, "uri", uri) ||
        !string_field(text_document, "text", text)) {
        return;
    }
    const long long version = version_field(text_document, 0);

    open_document entry;
    entry.doc.open(uri, text, version);
    entry.analysis = analyze_document(entry.doc);
    auto inserted = documents_.insert_or_assign(uri, std::move(entry));
    publish_diagnostics(inserted.first->second);
}

void server::handle_did_change(const json_value* params) {
    std::string uri;
    if (!text_document_uri(params, uri)) {
        return;
    }
    auto found = documents_.find(uri);
    if (found == documents_.end()) {
        return;
    }

    const json_value* changes = field(params, "contentChanges");
    std::string text;
    bool have_text = false;
    if (changes != nullptr && changes->is_array()) {
        // full sync: the last replacement is the current buffer. a client may
        // send several in one change event, so the earlier ones are history.
        for (const json_value& change : changes->items()) {
            if (string_field(&change, "text", text)) {
                have_text = true;
            }
        }
    }
    if (!have_text) {
        return;
    }

    found->second.doc.update_full(text,
                                  version_field(field(params, "textDocument"),
                                                found->second.doc.version()));
    found->second.analysis = analyze_document(found->second.doc);
    publish_diagnostics(found->second);
}

void server::handle_did_close(const json_value* params) {
    std::string uri;
    if (!text_document_uri(params, uri)) {
        return;
    }
    long long version = 0;
    auto found = documents_.find(uri);
    if (found != documents_.end()) {
        version = found->second.doc.version();
        documents_.erase(found);
    }
    publish_empty_diagnostics(uri, version);
}

void server::handle_hover(const json_value* id, const json_value* params) {
    if (id == nullptr) {
        return;
    }
    open_document* entry = find_document(params);
    std::size_t offset = 0;
    if (entry == nullptr || !request_offset(params, entry->doc, offset)) {
        respond(*id, json_value::make_null());
        return;
    }
    respond(*id, hover_at(entry->doc, entry->analysis.symbols, offset));
}

void server::handle_definition(const json_value* id,
                               const json_value* params) {
    if (id == nullptr) {
        return;
    }
    open_document* entry = find_document(params);
    std::size_t offset = 0;
    if (entry == nullptr || !request_offset(params, entry->doc, offset)) {
        respond(*id, json_value::make_null());
        return;
    }
    respond(*id,
            definition_at(entry->doc, entry->analysis.symbols, offset));
}

void server::handle_completion(const json_value* id,
                               const json_value* params) {
    if (id == nullptr) {
        return;
    }
    open_document* entry = find_document(params);
    if (entry == nullptr) {
        respond(*id, completions_to_json({}));
        return;
    }
    const json_value* position = field(params, "position");
    text_position parsed;
    std::size_t offset = 0;
    if (position == nullptr || !position_from_json(*position, parsed) ||
        !entry->doc.offset_at(parsed, offset)) {
        respond(*id, completions_to_json({}));
        return;
    }
    respond(*id, completions_to_json(build_completions(
                     entry->doc, entry->analysis.symbols, offset)));
}

void server::handle_document_symbol(const json_value* id,
                                    const json_value* params) {
    if (id == nullptr) {
        return;
    }
    open_document* entry = find_document(params);
    if (entry == nullptr) {
        respond(*id, json_value::make_array());
        return;
    }
    respond(*id, document_symbols_to_json(entry->doc,
                                          entry->analysis.symbols));
}

void server::handle_document_link(const json_value* id,
                                  const json_value* params) {
    if (id == nullptr) {
        return;
    }
    open_document* entry = find_document(params);
    if (entry == nullptr) {
        respond(*id, json_value::make_array());
        return;
    }
    respond(*id, document_links(entry->doc));
}

void server::handle_selection_range(const json_value* id,
                                    const json_value* params) {
    if (id == nullptr) {
        return;
    }
    open_document* entry = find_document(params);
    const json_value* positions = field(params, "positions");
    if (entry == nullptr || positions == nullptr || !positions->is_array()) {
        respond(*id, json_value::make_array());
        return;
    }
    std::vector<text_position> requested;
    for (const json_value& item : positions->items()) {
        text_position position;
        if (position_from_json(item, position)) {
            requested.push_back(position);
        }
    }
    respond(*id, selection_ranges(entry->doc, requested));
}

void server::handle_inlay_hint(const json_value* id,
                               const json_value* params) {
    if (id == nullptr) {
        return;
    }
    open_document* entry = find_document(params);
    if (entry == nullptr) {
        respond(*id, json_value::make_array());
        return;
    }
    text_range requested;
    const text_range* range = nullptr;
    const json_value* value = field(params, "range");
    if (value != nullptr && range_from_json(*value, requested)) {
        range = &requested;
    }
    respond(*id, inlay_hints(entry->doc, entry->analysis.symbols, range));
}

void server::handle_code_action(const json_value* id,
                                const json_value* params) {
    if (id == nullptr) {
        return;
    }
    open_document* entry = find_document(params);
    const json_value* value = field(params, "range");
    text_range requested;
    if (entry == nullptr || value == nullptr ||
        !range_from_json(*value, requested)) {
        respond(*id, json_value::make_array());
        return;
    }
    respond(*id, code_actions(entry->doc, requested));
}

void server::handle_references(const json_value* id,
                               const json_value* params) {
    if (id == nullptr) {
        return;
    }
    open_document* entry = find_document(params);
    std::size_t offset = 0;
    if (entry == nullptr || !request_offset(params, entry->doc, offset)) {
        respond(*id, json_value::make_array());
        return;
    }
    const json_value* context = field(params, "context");
    const json_value* include = field(context, "includeDeclaration");
    const bool include_declaration =
        include != nullptr && include->is_bool() ? include->as_bool() : true;
    respond(*id, references_to_json(entry->doc, entry->analysis.symbols,
                                    offset, include_declaration));
}

void server::handle_highlights(const json_value* id,
                               const json_value* params) {
    if (id == nullptr) {
        return;
    }
    open_document* entry = find_document(params);
    std::size_t offset = 0;
    if (entry == nullptr || !request_offset(params, entry->doc, offset)) {
        respond(*id, json_value::make_array());
        return;
    }
    respond(*id, document_highlights_to_json(entry->doc, offset));
}

void server::handle_workspace_symbol(const json_value* id,
                                     const json_value* params) {
    if (id == nullptr) {
        return;
    }
    std::string query;
    string_field(params, "query", query);
    std::vector<symbol_document> open;
    for (const auto& entry : documents_) {
        open.push_back({&entry.second.doc, &entry.second.analysis.symbols});
    }
    respond(*id, workspace_symbols_to_json(open, query));
}

void server::handle_prepare_rename(const json_value* id, const json_value* params) {
    if (id == nullptr) return;
    open_document* entry = find_document(params);
    std::size_t offset = 0;
    if (entry == nullptr || !request_offset(params, entry->doc, offset)) {
        respond(*id, json_value::make_null());
        return;
    }
    respond(*id, prepare_rename(entry->doc, entry->analysis.symbols, offset));
}

void server::handle_rename(const json_value* id, const json_value* params) {
    if (id == nullptr) return;
    open_document* entry = find_document(params);
    std::size_t offset = 0;
    std::string new_name;
    if (entry == nullptr || !request_offset(params, entry->doc, offset) ||
        !string_field(params, "newName", new_name)) {
        respond(*id, json_value::make_null());
        return;
    }
    respond(*id, rename_symbol(entry->doc, entry->analysis.symbols, offset, new_name));
}

void server::handle_signature_help(const json_value* id, const json_value* params) {
    if (id == nullptr) return;
    open_document* entry = find_document(params);
    std::size_t offset = 0;
    if (entry == nullptr || !request_offset(params, entry->doc, offset)) {
        respond(*id, json_value::make_null());
        return;
    }
    respond(*id, signature_help_at(entry->doc, entry->analysis.symbols, offset));
}

void server::handle_formatting(const json_value* id, const json_value* params) {
    if (id == nullptr) return;
    open_document* entry = find_document(params);
    if (entry == nullptr) {
        respond(*id, json_value::make_array());
        return;
    }
    respond(*id, format_document(entry->doc));
}

void server::handle_folding_range(const json_value* id, const json_value* params) {
    if (id == nullptr) return;
    open_document* entry = find_document(params);
    if (entry == nullptr) {
        respond(*id, json_value::make_array());
        return;
    }
    respond(*id, folding_ranges(entry->doc));
}

void server::handle_semantic_tokens_full(const json_value* id, const json_value* params) {
    if (id == nullptr) return;
    open_document* entry = find_document(params);
    if (entry == nullptr) {
        json_value out = json_value::make_object();
        out.set("data", json_value::make_array());
        respond(*id, std::move(out));
        return;
    }
    respond(*id, semantic_tokens_full(entry->doc, entry->analysis.symbols));
}

void server::handle_semantic_tokens_range(const json_value* id,
                                          const json_value* params) {
    if (id == nullptr) return;
    open_document* entry = find_document(params);
    const json_value* value = field(params, "range");
    text_range requested;
    if (entry == nullptr || value == nullptr ||
        !range_from_json(*value, requested)) {
        json_value out = json_value::make_object();
        out.set("data", json_value::make_array());
        respond(*id, std::move(out));
        return;
    }
    respond(*id, semantic_tokens_range(entry->doc, entry->analysis.symbols,
                                       requested));
}

} // namespace lsp
} // namespace virex
