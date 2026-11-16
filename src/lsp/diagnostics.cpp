#include "lsp/diagnostics.h"

#include "common/error.h"
#include "lang/module.h"

#include <exception>

namespace virex {
namespace lsp {

std::vector<diagnostic> compile_diagnostics(
    const std::string& source, const std::string& source_name,
    const std::vector<std::pair<std::string, std::string>>& visible_functions,
    const std::vector<std::pair<std::string, std::string>>& visible_types) {
    std::vector<diagnostic> out;
    module_compile_context context;
    context.source_name = source_name;
    context.require_main = false;
    context.lenient_types = true;
    context.visible_functions = visible_functions;
    context.visible_types = visible_types;
    try {
        // linking is deliberately skipped. an editor buffer is usually a
        // library fragment or a file that imports symbols the server has not
        // loaded, and both are valid things to type.
        module_unit unit = compile_module(source, context);
        (void)unit;
    } catch (const lang_error& error) {
        diagnostic entry;
        entry.message = error.what();
        entry.line = error.line == 0 ? 0 : error.line - 1;
        entry.column = error.column == 0 ? 0 : error.column - 1;
        entry.code = "compile";
        out.push_back(std::move(entry));
    } catch (const std::exception& error) {
        diagnostic entry;
        entry.message = error.what();
        entry.code = "compile";
        out.push_back(std::move(entry));
    } catch (...) {
        diagnostic entry;
        entry.message = "unknown compiler failure";
        entry.code = "compile";
        out.push_back(std::move(entry));
    }
    return out;
}

namespace {

json_value diagnostic_to_json(const diagnostic& entry,
                              const text_position& start) {
    text_position end = start;
    end.character += 1;

    json_value item = json_value::make_object();
    item.set("range", range_to_json({start, end}));
    item.set("severity", json_value::make_number(entry.severity));
    item.set("source", json_value::make_string(entry.source));
    item.set("message", json_value::make_string(entry.message));
    if (!entry.code.empty()) {
        item.set("code", json_value::make_string(entry.code));
    }
    return item;
}

} // namespace

json_value diagnostics_to_json(const std::vector<diagnostic>& diagnostics) {
    json_value out = json_value::make_array();
    for (const diagnostic& entry : diagnostics) {
        text_position start;
        start.line = entry.line;
        start.character = entry.column;
        out.push(diagnostic_to_json(entry, start));
    }
    return out;
}

json_value diagnostics_to_json(const document& doc,
                               const std::vector<diagnostic>& diagnostics) {
    json_value out = json_value::make_array();
    for (const diagnostic& entry : diagnostics) {
        text_position start;
        if (entry.line < doc.line_count()) {
            const std::size_t begin = doc.line_start(entry.line);
            const std::size_t end = doc.line_end(entry.line);
            const std::size_t byte = begin + entry.column;
            start = doc.position_at(byte > end ? end : byte);
        } else {
            start.line = entry.line;
            start.character = entry.column;
        }
        out.push(diagnostic_to_json(entry, start));
    }
    return out;
}

} // namespace lsp
} // namespace virex
