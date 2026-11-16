#include "test_harness.h"

#include "lsp/completion.h"
#include "lsp/document.h"
#include "lsp/symbols.h"

#include <string>
#include <vector>

namespace {

bool has_label(const std::vector<virex::lsp::completion_item>& items,
               const std::string& label) {
    for (const virex::lsp::completion_item& item : items) {
        if (item.label == label) {
            return true;
        }
    }
    return false;
}

const virex::lsp::completion_item* item_named(
    const std::vector<virex::lsp::completion_item>& items,
    const std::string& label) {
    for (const virex::lsp::completion_item& item : items) {
        if (item.label == label) {
            return &item;
        }
    }
    return nullptr;
}

} // namespace

void test_lsp_completion() {
    using namespace virex::lsp;
    using virex::json_value;

    const std::string source =
        "fn helper(value) { return value; }\n"
        "fn main() { }\n";
    document doc("file:///tmp/a.vx", source, 1);
    const symbol_index symbols = scan_symbols(source);

    const std::vector<completion_item> all = build_completions(doc, symbols, 0);
    require(has_label(all, "helper"), "function appears without a prefix");
    require(has_label(all, "value"), "parameter appears without a prefix");
    require(has_label(all, "fn"), "keyword appears without a prefix");
    require(has_label(all, "http_get"), "native appears without a prefix");

    const std::size_t he = source.find("helper") + 2;
    const std::vector<completion_item> filtered =
        build_completions(doc, symbols, he);
    require(has_label(filtered, "helper"), "matching prefix keeps helper");
    require(!has_label(filtered, "main"), "non matching prefix drops main");
    require(!has_label(filtered, "http_get"),
            "non matching prefix drops natives");

    document shadow("file:///tmp/b.vx", "let len = 1;\n", 1);
    const symbol_index shadow_symbols = scan_symbols(shadow.text());
    const std::vector<completion_item> shadowed =
        build_completions(shadow, shadow_symbols, 6);
    const completion_item* len = item_named(shadowed, "len");
    require(len != nullptr, "shadowed name appears once");
    require_eq(static_cast<std::int64_t>(len->kind), 6,
               "local declaration keeps variable kind");
    require(len->detail.find("global len") == 0,
            "local declaration detail wins over the builtin");

    const json_value json = completions_to_json(filtered);
    require(json.is_object(), "completion list is an object");
    require(!json.find("isIncomplete")->as_bool(), "list is complete");
    require(json.find("items")->is_array(), "items is an array");
    require_eq(static_cast<std::int64_t>(json.find("items")->items().size()),
               static_cast<std::int64_t>(filtered.size()),
               "item count matches");
}
