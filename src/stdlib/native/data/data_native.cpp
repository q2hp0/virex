#include "stdlib/native/data/data_native.h"

#include "stdlib/native/data/csv.h"
#include "stdlib/native/data/ini.h"
#include "stdlib/native/native_util.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace virex {

namespace {

using native::list;
using native::list_of_text;
using native::text;
using native::want_list;
using native::want_map;
using native::want_text;

char want_delimiter(native_context& ctx, const value* args, std::size_t argc,
                    const char* what) {
    if (argc < 2) {
        return ',';
    }
    const std::string choice = want_text(ctx, args[1], what);
    if (choice.size() != 1) {
        throw vm_error(std::string(what) + " expects a one character delimiter",
                       ctx.pc);
    }
    return choice[0];
}

std::vector<std::vector<std::string>> rows_of(native_context& ctx, value v,
                                              const char* what) {
    object_header* outer = want_list(ctx, v, what);
    std::vector<std::vector<std::string>> rows;
    rows.reserve(outer->length);
    for (std::uint32_t r = 0; r < outer->length; ++r) {
        object_header* inner = want_list(ctx, list_data(outer)[r], what);
        std::vector<std::string> row;
        row.reserve(inner->length);
        for (std::uint32_t f = 0; f < inner->length; ++f) {
            row.push_back(want_text(ctx, list_data(inner)[f], what));
        }
        rows.push_back(std::move(row));
    }
    return rows;
}

value rows_value(native_context& ctx,
                 const std::vector<std::vector<std::string>>& rows) {
    std::vector<value> out;
    out.reserve(rows.size());
    for (const std::vector<std::string>& row : rows) {
        out.push_back(list_of_text(ctx, row));
    }
    return list(ctx, out);
}

value n_csv_parse(native_context& ctx, const value* args, std::size_t argc) {
    const std::string source = want_text(ctx, args[0], "csv_parse");
    const char delimiter = want_delimiter(ctx, args, argc, "csv_parse");
    std::vector<std::vector<std::string>> rows;
    if (!datax::parse_csv(source, delimiter, rows)) {
        throw vm_error("csv_parse: unterminated quote", ctx.pc);
    }
    return rows_value(ctx, rows);
}

value n_csv_build(native_context& ctx, const value* args, std::size_t argc) {
    const std::vector<std::vector<std::string>> rows =
        rows_of(ctx, args[0], "csv_build");
    const char delimiter = want_delimiter(ctx, args, argc, "csv_build");
    return text(ctx, datax::build_csv(rows, delimiter));
}

value n_csv_records(native_context& ctx, const value* args, std::size_t) {
    object_header* outer = want_list(ctx, args[0], "csv_records");
    if (outer->length == 0) {
        return list(ctx, {});
    }
    object_header* header = want_list(ctx, list_data(outer)[0], "csv_records");
    std::vector<value> records;
    records.reserve(outer->length - 1);
    for (std::uint32_t r = 1; r < outer->length; ++r) {
        object_header* row = want_list(ctx, list_data(outer)[r], "csv_records");
        object_header* record = ctx.h.alloc_map();
        for (std::uint32_t f = 0; f < header->length; ++f) {
            const std::string name =
                want_text(ctx, list_data(header)[f], "csv_records");
            value cell = text(ctx, std::string());
            if (f < row->length) {
                cell = text(ctx,
                            want_text(ctx, list_data(row)[f], "csv_records"));
            }
            ctx.h.map_set(record, text(ctx, name), cell);
        }
        records.push_back(make_obj(record));
    }
    return list(ctx, records);
}

value n_csv_from_records(native_context& ctx, const value* args,
                         std::size_t) {
    object_header* records = want_list(ctx, args[0], "csv_from_records");
    object_header* columns = want_list(ctx, args[1], "csv_from_records");
    std::vector<std::vector<std::string>> rows;
    std::vector<std::string> header;
    header.reserve(columns->length);
    for (std::uint32_t c = 0; c < columns->length; ++c) {
        header.push_back(
            want_text(ctx, list_data(columns)[c], "csv_from_records"));
    }
    rows.push_back(std::move(header));
    for (std::uint32_t r = 0; r < records->length; ++r) {
        object_header* record =
            want_map(ctx, list_data(records)[r], "csv_from_records");
        std::vector<std::string> row;
        row.reserve(columns->length);
        for (std::uint32_t c = 0; c < columns->length; ++c) {
            const std::string name =
                want_text(ctx, list_data(columns)[c], "csv_from_records");
            value cell = null_value;
            if (!ctx.h.map_get(record, text(ctx, name), cell)) {
                row.push_back(std::string());
                continue;
            }
            row.push_back(want_text(ctx, cell, "csv_from_records"));
        }
        rows.push_back(std::move(row));
    }
    return text(ctx, datax::build_csv(rows, ','));
}

value n_ini_parse(native_context& ctx, const value* args, std::size_t) {
    std::vector<datax::ini_section> sections;
    if (!datax::parse_ini(want_text(ctx, args[0], "ini_parse"), sections)) {
        throw vm_error("ini_parse: section header is missing ']'", ctx.pc);
    }
    object_header* out = ctx.h.alloc_map();
    for (const datax::ini_section& section : sections) {
        object_header* entries = ctx.h.alloc_map();
        for (const auto& entry : section.entries) {
            ctx.h.map_set(entries, text(ctx, entry.first),
                          text(ctx, entry.second));
        }
        ctx.h.map_set(out, text(ctx, section.name), make_obj(entries));
    }
    return make_obj(out);
}

value n_ini_build(native_context& ctx, const value* args, std::size_t) {
    object_header* sections = want_map(ctx, args[0], "ini_build");
    std::vector<datax::ini_section> parsed;
    const std::uint32_t pairs = sections->length / 2;
    parsed.reserve(pairs);
    for (std::uint32_t p = 0; p < pairs; ++p) {
        datax::ini_section section;
        section.name = want_text(ctx, sections->items[2 * p], "ini_build");
        object_header* entries =
            want_map(ctx, sections->items[2 * p + 1], "ini_build");
        const std::uint32_t entry_pairs = entries->length / 2;
        section.entries.reserve(entry_pairs);
        for (std::uint32_t e = 0; e < entry_pairs; ++e) {
            section.entries.emplace_back(
                want_text(ctx, entries->items[2 * e], "ini_build"),
                want_text(ctx, entries->items[2 * e + 1], "ini_build"));
        }
        parsed.push_back(std::move(section));
    }
    return text(ctx, datax::build_ini(parsed));
}

value n_ini_get(native_context& ctx, const value* args, std::size_t argc) {
    object_header* sections = want_map(ctx, args[0], "ini_get");
    const std::string section_name = want_text(ctx, args[1], "ini_get");
    const std::string key = want_text(ctx, args[2], "ini_get");
    const value fallback = argc > 3 ? args[3] : null_value;

    value section = null_value;
    if (!ctx.h.map_get(sections, text(ctx, section_name), section)) {
        return fallback;
    }
    object_header* entries = want_map(ctx, section, "ini_get");
    value found = null_value;
    if (!ctx.h.map_get(entries, text(ctx, key), found)) {
        return fallback;
    }
    return found;
}

} // namespace

const native_entry data_native_table[] = {
    {"csv_parse", 1, n_csv_parse, 1, 2},
    {"csv_build", 1, n_csv_build, 1, 2},
    {"csv_records", 1, n_csv_records},
    {"csv_from_records", 2, n_csv_from_records},
    {"ini_parse", 1, n_ini_parse},
    {"ini_build", 1, n_ini_build},
    {"ini_get", 3, n_ini_get, 3, 4},
};

const std::size_t data_native_count =
    sizeof(data_native_table) / sizeof(data_native_table[0]);

} // namespace virex
