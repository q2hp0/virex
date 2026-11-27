#include "test_harness.h"

#include "lsp/formatting.h"

void test_lsp_formatter() {
    using namespace virex::lsp;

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
}
