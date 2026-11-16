#include "test_harness.h"

#include "lsp/analysis.h"
#include "lsp/diagnostics.h"
#include "lsp/uri.h"

#include <filesystem>
#include <fstream>
#include <string>

namespace {

void write_text(const std::filesystem::path& path, const std::string& text) {
    std::ofstream file(path, std::ios::binary);
    file << text;
}

} // namespace

void test_lsp_diagnostics() {
    using namespace virex::lsp;
    using virex::json_value;

    require(compile_diagnostics("fn helper() { return 1; }", "a.vx").empty(),
            "a library fragment without main is valid");

    require(compile_diagnostics(
                "fn main() { return 1; }", "a.vx").empty(),
            "a complete program is valid");

    // an editor buffer may name a type or interface the server has not
    // resolved yet, so annotations that cannot be decoded are left unchecked
    require(compile_diagnostics(
                "fn later(a: Pending): Pending { return a; }", "a.vx").empty(),
            "an unresolved annotation is not a diagnostic");
    require(compile_diagnostics(
                "interface Shape { fn area(self): real; }\n"
                "fn use(s: Shape): real { return s.area(); }\n",
                "a.vx").empty(),
            "an interface only fragment analyzes cleanly");
    require(compile_diagnostics(
                "interface Shape { fn area(self): real; }\n"
                "type Circle implements Shape { r: real, }\n"
                "fn Circle.area(self): real { return 3.0 * self.r * self.r; }\n"
                "fn use(s: Shape): real { return s.area(); }\n",
                "a.vx").empty(),
            "layered typed fields and interfaces analyze cleanly");
    require(compile_diagnostics(
                "type Box { size: int, }\n"
                "fn main() { let b = Box(1); b.size = \"no\"; return b.size; }\n",
                "a.vx").empty(),
            "a field annotation is not checked while editing");

    // a real syntax error still wins over leniency
    const std::vector<diagnostic> later_broken =
        compile_diagnostics("fn main() { let x: int = ; }", "a.vx");
    require_eq(static_cast<std::int64_t>(later_broken.size()), 1,
               "a malformed annotated declaration is reported");

    const std::vector<diagnostic> broken =
        compile_diagnostics("fn main( {", "a.vx");
    require_eq(static_cast<std::int64_t>(broken.size()), 1,
               "the first compile failure is reported");
    require_str(broken.front().code, "compile", "diagnostic carries a code");
    require_str(broken.front().source, "virex", "diagnostic carries a source");
    require(!broken.front().message.empty(), "diagnostic has a message");

    const json_value json = diagnostics_to_json(broken);
    require(json.is_array(), "diagnostics render as an array");
    require_eq(static_cast<std::int64_t>(json.items().size()), 1,
               "one diagnostic entry");
    const json_value& item = json.items().front();
    require(item.find("range") != nullptr, "diagnostic has a range");
    require(item.find("severity")->as_number() == 1.0, "severity is error");
    require(item.find("message")->is_string(), "message is a string");
    require(item.find("code")->as_string() == "compile", "code is preserved");

    const text_range range = [&item] {
        text_range parsed;
        require(range_from_json(*item.find("range"), parsed),
                "diagnostic range parses");
        return parsed;
    }();
    require_eq(static_cast<std::int64_t>(range.start.line), 0,
               "line is zero based");
    require_eq(static_cast<std::int64_t>(range.end.character),
               static_cast<std::int64_t>(range.start.character) + 1,
               "range is one character wide");

    require(diagnostics_to_json({}).is_array(), "empty diagnostics are valid");

    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "virex_lsp_import_test";
    std::error_code cleanup;
    fs::remove_all(dir, cleanup);
    fs::create_directories(dir);
    write_text(dir / "helper.vx",
               "fn shared(n) { return n + 1; }\n"
               "type Item { value }\n");

    const std::string imported =
        "import \"helper.vx\";\n"
        "fn main() { let item = Item(1); return shared(item.value); }\n";
    document doc(path_to_uri((dir / "main.vx").string()), imported, 1);
    const document_analysis analysis = analyze_document(doc);
    require(analysis.diagnostics.empty(),
            "imported functions and types resolve during analysis");
    require(!analysis.symbols.all.empty(), "analysis still scans symbols");

    const std::string missing =
        "import \"missing.vx\";\n"
        "fn helper() { return 1; }\n";
    document unresolved(path_to_uri((dir / "missing_main.vx").string()),
                        missing, 1);
    require(analyze_document(unresolved).diagnostics.empty(),
            "an unresolved import does not block local diagnostics");

    const document unicode(
        path_to_uri((dir / "unicode.vx").string()),
        "fn main() { let s = \"\xf0\x9f\x98\x80\"; let x = ; }\n", 1);
    const std::vector<diagnostic> positioned =
        compile_diagnostics(unicode.text(), "unicode.vx");
    require_eq(static_cast<std::int64_t>(positioned.size()), 1,
               "unicode source reports one error");
    const json_value mapped = diagnostics_to_json(unicode, positioned);
    const text_range mapped_range = [&mapped] {
        text_range parsed;
        require(range_from_json(*mapped.items().front().find("range"), parsed),
                "unicode diagnostic range parses");
        return parsed;
    }();
    require_eq(static_cast<std::int64_t>(mapped_range.start.line), 0,
               "unicode diagnostic keeps its line");
    require(mapped_range.start.character < positioned.front().column,
            "byte columns shrink when the prefix contains a surrogate pair");

    fs::remove_all(dir, cleanup);
}
