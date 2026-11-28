#pragma once

#include "common/json_writer.h"
#include "lsp/document.h"
#include "lsp/workspace_symbols.h"

#include <cstddef>
#include <vector>

namespace virex {
namespace lsp {

// a lexical call hierarchy item. ranges cover the whole function body while
// selectionRange covers just the declared name, like other lsp items.
struct call_item {
    std::string name;
    std::string detail;
    std::string uri;
    text_range range;
    text_range selection;
    std::size_t start = 0;
    std::size_t end = 0;
    int kind = 12;
};

struct call_relation {
    call_item item;
    std::vector<text_range> from;
};

// builds the item under the cursor. returns null when the word is not a
// function or method declaration reference.
json_value prepare_call_hierarchy(const symbol_document& current,
                                  std::size_t offset);

// parses the item a client sends back with an incomingCalls/outgoingCalls
// request. range offsets are resolved through the named open document.
bool call_item_from_json(const json_value& value,
                         const std::vector<symbol_document>& documents,
                         call_item& out);

std::vector<call_relation> incoming_call_relations(
    const call_item& item, const std::vector<symbol_document>& documents);

std::vector<call_relation> outgoing_call_relations(
    const call_item& item, const std::vector<symbol_document>& documents);

json_value call_items_to_json(const std::vector<call_relation>& relations);

} // namespace lsp
} // namespace virex
