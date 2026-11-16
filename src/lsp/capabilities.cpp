#include "lsp/capabilities.h"

namespace virex {
namespace lsp {

json_value server_capabilities() {
    json_value sync = json_value::make_object();
    sync.set("openClose", json_value::make_bool(true));
    // one is full document sync. incremental edits would be cheaper for large
    // files, but a full replacement cannot drift out of step with the client.
    sync.set("change", json_value::make_number(1));
    sync.set("save", json_value::make_bool(false));

    json_value completion = json_value::make_object();
    json_value triggers = json_value::make_array();
    triggers.push(json_value::make_string("."));
    triggers.push(json_value::make_string(":"));
    completion.set("triggerCharacters", std::move(triggers));
    completion.set("resolveProvider", json_value::make_bool(false));

    json_value capabilities = json_value::make_object();
    capabilities.set("textDocumentSync", std::move(sync));
    capabilities.set("hoverProvider", json_value::make_bool(true));
    capabilities.set("definitionProvider", json_value::make_bool(true));
    capabilities.set("referencesProvider", json_value::make_bool(true));
    capabilities.set("documentHighlightProvider", json_value::make_bool(true));
    capabilities.set("documentSymbolProvider", json_value::make_bool(true));
    capabilities.set("workspaceSymbolProvider", json_value::make_bool(true));
    capabilities.set("completionProvider", std::move(completion));
    return capabilities;
}

json_value initialize_result() {
    json_value server_info = json_value::make_object();
    server_info.set("name", json_value::make_string("virex"));
    server_info.set("version", json_value::make_string("0.9"));

    json_value out = json_value::make_object();
    out.set("capabilities", server_capabilities());
    out.set("serverInfo", std::move(server_info));
    return out;
}

} // namespace lsp
} // namespace virex
