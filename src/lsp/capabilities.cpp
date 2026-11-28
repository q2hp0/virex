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

    json_value signature = json_value::make_object();
    json_value sig_triggers = json_value::make_array();
    sig_triggers.push(json_value::make_string("("));
    sig_triggers.push(json_value::make_string(","));
    signature.set("triggerCharacters", std::move(sig_triggers));
    signature.set("retriggerCharacters", json_value::make_array());

    json_value rename = json_value::make_object();
    rename.set("prepareProvider", json_value::make_bool(true));

    json_value document_link = json_value::make_object();
    document_link.set("resolveProvider", json_value::make_bool(false));

    json_value code_lens = json_value::make_object();
    code_lens.set("resolveProvider", json_value::make_bool(false));

    json_value semantic_tokens = json_value::make_object();
    json_value legend = json_value::make_object();
    json_value token_types = json_value::make_array();
    token_types.push(json_value::make_string("namespace"));
    token_types.push(json_value::make_string("type"));
    token_types.push(json_value::make_string("class"));
    token_types.push(json_value::make_string("enum"));
    token_types.push(json_value::make_string("interface"));
    token_types.push(json_value::make_string("struct"));
    token_types.push(json_value::make_string("typeParameter"));
    token_types.push(json_value::make_string("parameter"));
    token_types.push(json_value::make_string("variable"));
    token_types.push(json_value::make_string("property"));
    token_types.push(json_value::make_string("enumMember"));
    token_types.push(json_value::make_string("function"));
    token_types.push(json_value::make_string("method"));
    token_types.push(json_value::make_string("macro"));
    token_types.push(json_value::make_string("keyword"));
    token_types.push(json_value::make_string("comment"));
    token_types.push(json_value::make_string("string"));
    token_types.push(json_value::make_string("number"));
    token_types.push(json_value::make_string("operator"));
    json_value token_modifiers = json_value::make_array();
    token_modifiers.push(json_value::make_string("declaration"));
    token_modifiers.push(json_value::make_string("definition"));
    token_modifiers.push(json_value::make_string("readonly"));
    legend.set("tokenTypes", std::move(token_types));
    legend.set("tokenModifiers", std::move(token_modifiers));
    semantic_tokens.set("legend", std::move(legend));
    json_value full_tokens = json_value::make_object();
    full_tokens.set("delta", json_value::make_bool(true));
    semantic_tokens.set("full", std::move(full_tokens));
    semantic_tokens.set("range", json_value::make_bool(true));

    json_value capabilities = json_value::make_object();
    capabilities.set("textDocumentSync", std::move(sync));
    capabilities.set("hoverProvider", json_value::make_bool(true));
    capabilities.set("definitionProvider", json_value::make_bool(true));
    capabilities.set("declarationProvider", json_value::make_bool(true));
    capabilities.set("referencesProvider", json_value::make_bool(true));
    capabilities.set("implementationProvider", json_value::make_bool(true));
    capabilities.set("typeDefinitionProvider", json_value::make_bool(true));
    capabilities.set("documentHighlightProvider", json_value::make_bool(true));
    capabilities.set("callHierarchyProvider", json_value::make_bool(true));
    capabilities.set("documentSymbolProvider", json_value::make_bool(true));
    capabilities.set("workspaceSymbolProvider", json_value::make_bool(true));
    capabilities.set("codeLensProvider", std::move(code_lens));
    capabilities.set("completionProvider", std::move(completion));
    capabilities.set("signatureHelpProvider", std::move(signature));
    capabilities.set("renameProvider", std::move(rename));
    capabilities.set("semanticTokensProvider", std::move(semantic_tokens));
    capabilities.set("documentFormattingProvider", json_value::make_bool(true));
    capabilities.set("documentRangeFormattingProvider",
                     json_value::make_bool(true));
    capabilities.set("foldingRangeProvider", json_value::make_bool(true));
    capabilities.set("selectionRangeProvider", json_value::make_bool(true));
    capabilities.set("inlayHintProvider", json_value::make_bool(true));
    capabilities.set("codeActionProvider", json_value::make_bool(true));
    capabilities.set("documentLinkProvider", std::move(document_link));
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
