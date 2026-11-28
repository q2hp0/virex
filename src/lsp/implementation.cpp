#include "lsp/implementation.h"

#include "lsp/symbols.h"

#include <algorithm>
#include <set>
#include <string>

namespace virex {
namespace lsp {

namespace {

constexpr std::size_t implementation_limit = 500;

bool interface_method(const symbol& entry) {
    return entry.kind == symbol_kind::method &&
           entry.detail.compare(0, 17, "interface method ") == 0;
}

bool record_method(const symbol& entry) {
    return entry.kind == symbol_kind::method && !interface_method(entry);
}

bool callable(const symbol& entry) {
    return record_method(entry) || interface_method(entry) ||
           entry.kind == symbol_kind::function;
}

std::string interface_name(const symbol& entry) {
    if (!interface_method(entry)) {
        return "";
    }
    const std::size_t dot = entry.detail.find('.');
    if (dot == std::string::npos) {
        return "";
    }
    return entry.detail.substr(17, dot - 17);
}

} // namespace

json_value implementation_locations(
    const std::vector<symbol_document>& documents,
    const symbol_document& current, std::size_t offset) {
    json_value out = json_value::make_array();
    if (current.doc == nullptr || current.symbols == nullptr) {
        return out;
    }
    std::size_t begin = 0;
    std::size_t length = 0;
    if (!current.doc->word_at(offset, begin, length)) {
        return out;
    }
    const std::string name = current.doc->text().substr(begin, length);

    const symbol* at_cursor = current.symbols->at(begin);
    if (at_cursor == nullptr) {
        at_cursor = current.symbols->resolve(name, begin);
    }
    const bool from_interface = at_cursor != nullptr && interface_method(*at_cursor);
    const bool from_record = at_cursor != nullptr && record_method(*at_cursor);
    const bool from_type = at_cursor != nullptr &&
                           at_cursor->kind == symbol_kind::interface;

    std::set<std::string> interface_methods;
    if (from_type) {
        for (const symbol_document& scan : documents) {
            if (scan.doc == nullptr || scan.symbols == nullptr) {
                continue;
            }
            for (const symbol& entry : scan.symbols->all) {
                if (interface_method(entry) && interface_name(entry) == name) {
                    interface_methods.insert(entry.name);
                }
            }
        }
    }

    std::set<std::string> emitted;
    std::size_t count = 0;
    for (const symbol_document& current_doc : documents) {
        if (current_doc.doc == nullptr || current_doc.symbols == nullptr) {
            continue;
        }
        for (const symbol& entry : current_doc.symbols->all) {
            if (!callable(entry)) {
                continue;
            }
            bool wanted = false;
            if (from_interface) {
                wanted = record_method(entry) && entry.name == name;
            } else if (from_type) {
                wanted = record_method(entry) &&
                         interface_methods.count(entry.name) != 0;
            } else if (from_record) {
                wanted = interface_method(entry) && entry.name == name;
            } else {
                wanted = callable(entry) && entry.name == name &&
                         !(current_doc.doc->uri() == current.doc->uri() &&
                           entry.offset == begin);
            }
            if (!wanted) {
                continue;
            }
            const std::string key = current_doc.doc->uri() + "\0" +
                                    std::to_string(entry.offset);
            if (!emitted.insert(key).second) {
                continue;
            }
            out.push(location_to_json(
                current_doc.doc->uri(),
                current_doc.doc->range_of(entry.offset, entry.length)));
            if (++count >= implementation_limit) {
                return out;
            }
        }
    }
    return out;
}

} // namespace lsp
} // namespace virex
