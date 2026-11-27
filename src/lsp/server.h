#pragma once

#include "common/json_writer.h"
#include "lsp/analysis.h"
#include "lsp/document.h"
#include "lsp/protocol.h"

#include <iosfwd>
#include <map>
#include <string>
#include <vector>

namespace virex {
namespace lsp {

// the language server is deliberately synchronous. one request at a time keeps
// document versions and diagnostics ordered without a lock, and editors send a
// full text replacement on every edit anyway.
class server {
public:
    explicit server(std::ostream* log = nullptr);

    // reads framed requests until exit or end of stream. returns zero for a
    // clean shutdown and one for a broken frame or a dead output stream.
    int run(std::istream& in, std::ostream& out);

    // handles one unframed json message. exposed for tests so they can inspect
    // the outbox without a socket or a process.
    void handle_message(const std::string& body);
    std::vector<std::string> take_outbox();

    bool shutdown_requested() const { return shutdown_; }
    bool exit_requested() const { return exit_; }

private:
    struct open_document {
        document doc;
        document_analysis analysis;
    };

    void push(json_value message);
    void respond(const json_value& id, json_value result);
    void respond_error(const json_value& id, int code,
                       const std::string& message);
    void publish_diagnostics(const open_document& entry);
    void publish_empty_diagnostics(const std::string& uri, long long version);

    open_document* find_document(const json_value* params);

    void handle_initialize(const json_value* id);
    void handle_shutdown(const json_value* id);
    void handle_did_open(const json_value* params);
    void handle_did_change(const json_value* params);
    void handle_did_close(const json_value* params);
    void handle_hover(const json_value* id, const json_value* params);
    void handle_definition(const json_value* id, const json_value* params);
    void handle_completion(const json_value* id, const json_value* params);
    void handle_document_symbol(const json_value* id,
                                const json_value* params);
    void handle_document_link(const json_value* id, const json_value* params);
    void handle_selection_range(const json_value* id, const json_value* params);
    void handle_inlay_hint(const json_value* id, const json_value* params);
    void handle_code_action(const json_value* id, const json_value* params);
    void handle_references(const json_value* id, const json_value* params);
    void handle_highlights(const json_value* id, const json_value* params);
    void handle_workspace_symbol(const json_value* id,
                                 const json_value* params);
    void handle_prepare_rename(const json_value* id, const json_value* params);
    void handle_rename(const json_value* id, const json_value* params);
    void handle_signature_help(const json_value* id, const json_value* params);
    void handle_formatting(const json_value* id, const json_value* params);
    void handle_folding_range(const json_value* id, const json_value* params);
    void handle_semantic_tokens_full(const json_value* id, const json_value* params);
    void handle_semantic_tokens_range(const json_value* id, const json_value* params);

    std::map<std::string, open_document> documents_;
    std::vector<std::string> outbox_;
    std::ostream* log_ = nullptr;
    bool shutdown_ = false;
    bool exit_ = false;
};

} // namespace lsp
} // namespace virex
