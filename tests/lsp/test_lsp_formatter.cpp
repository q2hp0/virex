#include "test_harness.h"

#include "lsp/formatting.h"

void test_lsp_formatter() {
    using namespace virex::lsp;
    using virex::json_value;

    const std::string messy =
        "fn main() {\n"
        "let x = 1;\n"
        "    if (x) {\n"
        "println(x);\n"
        "}\n"
        "}\n";
    const std::string tidy =
        "fn main() {\n"
        "    let x = 1;\n"
        "    if (x) {\n"
        "        println(x);\n"
        "    }\n"
        "}\n";
    require_str(format_source(messy), tidy, "formatter fixes indentation");
    require_str(format_source(tidy), tidy, "formatter is idempotent");

    const std::string with_string =
        "fn main() {\n"
        "println(\"{oops}\");\n"
        "}\n";
    const std::string tidy_string =
        "fn main() {\n"
        "    println(\"{oops}\");\n"
        "}\n";
    require_str(format_source(with_string), tidy_string,
                "braces inside strings do not change indentation");

    const std::string trailing = "let x = 1;   \n\n";
    const std::string tidy_trailing = "let x = 1;\n\n";
    require_str(format_source(trailing), tidy_trailing,
                "trailing spaces are removed but blank lines stay");

    document buffer("file:///tmp/range.vx", messy);
    const json_value edits = format_document_range(
        buffer, text_range{text_position{1, 0}, text_position{4, 0}});
    require_eq(static_cast<std::int64_t>(edits.items().size()), 2,
               "range formatting edits only changed lines in the selection");
    const json_value* first = &edits.items()[0];
    const json_value* first_range = first->find("range");
    require(first_range != nullptr &&
                first_range->find("start")->find("line")->as_number() == 1.0 &&
                first->find("newText")->as_string() == "    let x = 1;",
            "first range edit rewrites line one");
    const json_value* second = &edits.items()[1];
    require(second->find("range")->find("start")->find("line")->as_number() ==
                3.0 &&
                second->find("newText")->as_string() == "        println(x);",
            "second range edit rewrites line three");

    const json_value unchanged = format_document_range(
        buffer, text_range{text_position{2, 0}, text_position{3, 0}});
    require_eq(static_cast<std::int64_t>(unchanged.items().size()), 0,
               "already tidy lines produce no edits");
}
