#include "stdlib/native/native.h"

#include "bytecode/opcode.h"
#include "bytecode/program.h"
#include "common/error.h"
#include "gc/heap/heap.h"
#include "stdlib/builtins.h"
#include "stdlib/native/path/path_native.h"
#include "stdlib/native/json/json_native.h"
#include "stdlib/native/net/net_native.h"
#include "stdlib/native/http/http_native.h"
#include "stdlib/native/process/process_native.h"
#include "stdlib/native/encoding/encoding_native.h"
#include "stdlib/native/encoding/encoding_extra_native.h"
#include "stdlib/native/crypto/crypto_native.h"
#include "stdlib/native/bits/bits_native.h"
#include "stdlib/native/math/math_native.h"
#include "stdlib/native/fs/fs_native.h"
#include "stdlib/native/fs/fs_io.h"
#include "stdlib/native/sys/sys_native.h"
#include "stdlib/native/text/text_native.h"
#include "stdlib/native/data/data_native.h"
#include "stdlib/native/net/net_options_native.h"
#include "stdlib/native/net/net_unix_native.h"
#include "stdlib/native/net/net_iface_native.h"
#include "stdlib/native/http/http_extra_native.h"
#include "stdlib/native/time/time_native.h"
#include "stdlib/native/glob/glob_native.h"
#include "stdlib/native/term/term_native.h"
#include "stdlib/native/encoding/base85_native.h"
#include "stdlib/native/regex/regex_native.h"
#include "stdlib/native/random/random_native.h"
#include "stdlib/native/color/color_native.h"
#include "stdlib/native/semver/semver_native.h"
#include "stdlib/native/duration/duration_native.h"
#include "stdlib/native/binary/binary_native.h"
#include "stdlib/native/uuid/uuid_native.h"
#include "stdlib/native/toml/toml_native.h"
#include "stdlib/native/compress/compress_native.h"
#include "stdlib/native/error/error_native.h"
#include "stdlib/native/tar/tar_native.h"
#include "stdlib/native/xml/xml_native.h"
#include "stdlib/native/geo/geo_native.h"
#include "stdlib/native/units/units_native.h"
#include "stdlib/native/validate/validate_native.h"
#include "stdlib/native/matrix/matrix_native.h"
#include "stdlib/native/stats/stats_native.h"
#include "stdlib/native/task/task_native.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <deque>
#include <mutex>
#include <sstream>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

namespace virex {

namespace {

namespace fs = std::filesystem;

std::string want_string(native_context& ctx, value v, const char* what) {
    object_header* o = ctx.h.object_of(v);
    if (o == nullptr || o->kind != obj_kind::string) {
        throw vm_error(std::string(what) + " expects a string", ctx.pc);
    }
    return std::string(string_data(o), o->length);
}

std::int64_t want_int(native_context& ctx, value v, const char* what) {
    if (!is_int(v)) {
        throw vm_error(std::string(what) + " expects an int", ctx.pc);
    }
    return int_of(v);
}

object_header* want_list(native_context& ctx, value v, const char* what) {
    object_header* o = ctx.h.object_of(v);
    if (o == nullptr || o->kind != obj_kind::list) {
        throw vm_error(std::string(what) + " expects a list", ctx.pc);
    }
    return o;
}

value make_text(native_context& ctx, const std::string& text) {
    return make_obj(ctx.h.alloc_string(text.data(), text.size()));
}

std::string text_of(value v, const heap& h, std::size_t pc) {
    object_header* o = h.object_of(v);
    if (o != nullptr && o->kind == obj_kind::string) {
        return std::string(string_data(o), o->length);
    }
    return format_value(v, h, pc);
}

// io

value n_read_file(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_fs_read) {
        throw vm_error("read_file is disabled by sandbox policy", ctx.pc, "security");
    }
    std::string path = want_string(ctx, args[0], "read_file");
    std::string text;
    std::error_code ec;
    constexpr std::size_t max_native_read = 64 * 1024 * 1024;
    if (!fsx::read_file(path, text, max_native_read, ec)) {
        if (ec == std::errc::file_too_large) {
            throw vm_error("read_file: file is too large: " + path, ctx.pc);
        }
        throw vm_error("read_file: cannot read " + path, ctx.pc);
    }
    return make_text(ctx, text);
}

value n_write_file(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_fs_write) {
        throw vm_error("write_file is disabled by sandbox policy", ctx.pc, "security");
    }
    std::string path = want_string(ctx, args[0], "write_file");
    std::string text = want_string(ctx, args[1], "write_file");
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        throw vm_error("write_file: cannot write " + path, ctx.pc);
    }
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!out.good()) {
        throw vm_error("write_file: short write to " + path, ctx.pc);
    }
    return null_value;
}

value n_append_file(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_fs_write) {
        throw vm_error("append_file is disabled by sandbox policy", ctx.pc, "security");
    }
    std::string path = want_string(ctx, args[0], "append_file");
    std::string text = want_string(ctx, args[1], "append_file");
    std::ofstream out(path, std::ios::binary | std::ios::app);
    if (!out) {
        throw vm_error("append_file: cannot write " + path, ctx.pc);
    }
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!out.good()) {
        throw vm_error("append_file: short write to " + path, ctx.pc);
    }
    return null_value;
}

value n_file_exists(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_fs_read) {
        throw vm_error("file_exists is disabled by sandbox policy", ctx.pc, "security");
    }
    std::string path = want_string(ctx, args[0], "file_exists");
    std::error_code ec;
    bool ok = fs::is_regular_file(path, ec) && !ec;
    return make_bool(ok);
}

value n_dir_exists(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_fs_read) {
        throw vm_error("dir_exists is disabled by sandbox policy", ctx.pc, "security");
    }
    std::string path = want_string(ctx, args[0], "dir_exists");
    std::error_code ec;
    bool ok = fs::is_directory(path, ec) && !ec;
    return make_bool(ok);
}

value n_file_size(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_fs_read) {
        throw vm_error("file_size is disabled by sandbox policy", ctx.pc, "security");
    }
    std::string path = want_string(ctx, args[0], "file_size");
    std::error_code ec;
    auto n = fs::file_size(path, ec);
    if (ec) {
        return make_int(-1);
    }
    if (n > static_cast<std::uintmax_t>((1ull << 62) - 1)) {
        throw vm_error("file_size: file is too large", ctx.pc);
    }
    return make_int(static_cast<std::int64_t>(n));
}

value n_remove_file(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_fs_write) {
        throw vm_error("remove_file is disabled by sandbox policy", ctx.pc, "security");
    }
    std::string path = want_string(ctx, args[0], "remove_file");
    std::error_code ec;
    bool ok = fs::remove(path, ec);
    return make_bool(ok && !ec);
}

value n_list_dir(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_fs_read) {
        throw vm_error("list_dir is disabled by sandbox policy", ctx.pc, "security");
    }
    std::string path = want_string(ctx, args[0], "list_dir");
    std::error_code ec;
    constexpr std::size_t max_dir_entries = 65536;
    std::vector<std::string> names;
    for (const auto& entry : fs::directory_iterator(path, ec)) {
        if (names.size() >= max_dir_entries) {
            throw vm_error("list_dir: too many entries in " + path, ctx.pc);
        }
        names.push_back(entry.path().filename().string());
    }
    if (ec) {
        throw vm_error("list_dir: cannot read " + path, ctx.pc);
    }
    std::sort(names.begin(), names.end());
    object_header* list = ctx.h.alloc_list(names.size());
    value* items = list_data(list);
    for (std::size_t i = 0; i < names.size(); ++i) {
        items[i] = make_obj(ctx.h.alloc_string(names[i].data(), names[i].size()));
    }
    return make_obj(list);
}

// process and environment

value n_args(native_context& ctx, const value*, std::size_t) {
    const std::vector<std::string> empty;
    const std::vector<std::string>& args =
        ctx.program_args != nullptr ? *ctx.program_args : empty;
    object_header* list = ctx.h.alloc_list(args.size());
    value* items = list_data(list);
    for (std::size_t i = 0; i < args.size(); ++i) {
        items[i] = make_obj(ctx.h.alloc_string(args[i].data(), args[i].size()));
    }
    return make_obj(list);
}

value n_env(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_env) {
        throw vm_error("env is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    std::string name = want_string(ctx, args[0], "env");
    const char* v = std::getenv(name.c_str());
    if (v == nullptr) {
        return null_value;
    }
    return make_text(ctx, v);
}

value n_time_ms(native_context&, const value*, std::size_t) {
    auto now = std::chrono::steady_clock::now().time_since_epoch();
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now).count();
    return make_int(static_cast<std::int64_t>(ms));
}

value n_sleep_ms(native_context& ctx, const value* args, std::size_t) {
    std::int64_t ms = want_int(ctx, args[0], "sleep_ms");
    if (ms < 0) {
        throw vm_error("sleep_ms expects a non negative int", ctx.pc);
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
    return null_value;
}

value n_exit(native_context& ctx, const value* args, std::size_t) {
    ctx.exit_code = static_cast<int>(want_int(ctx, args[0], "exit"));
    ctx.exit_requested = true;
    return null_value;
}

value n_read_line(native_context& ctx, const value*, std::size_t) {
    std::string line;
    if (!std::getline(std::cin, line)) {
        return null_value;
    }
    return make_text(ctx, line);
}

// text and collections

value n_split(native_context& ctx, const value* args, std::size_t) {
    std::string text = want_string(ctx, args[0], "split");
    std::string sep = want_string(ctx, args[1], "split");

    std::vector<std::string> parts;
    if (sep.empty()) {
        parts.reserve(text.size());
        for (char c : text) {
            parts.emplace_back(1, c);
        }
    } else {
        std::size_t start = 0;
        while (true) {
            std::size_t at = text.find(sep, start);
            if (at == std::string::npos) {
                parts.push_back(text.substr(start));
                break;
            }
            parts.push_back(text.substr(start, at - start));
            start = at + sep.size();
        }
    }

    object_header* list = ctx.h.alloc_list(parts.size());
    value* items = list_data(list);
    for (std::size_t i = 0; i < parts.size(); ++i) {
        items[i] = make_obj(ctx.h.alloc_string(parts[i].data(), parts[i].size()));
    }
    return make_obj(list);
}

value n_join(native_context& ctx, const value* args, std::size_t) {
    object_header* list = want_list(ctx, args[0], "join");
    std::string sep = want_string(ctx, args[1], "join");
    std::string out;
    for (std::uint32_t i = 0; i < list->length; ++i) {
        if (i != 0) {
            out += sep;
        }
        out += text_of(list_data(list)[i], ctx.h, ctx.pc);
    }
    return make_text(ctx, out);
}

value n_sort(native_context& ctx, const value* args, std::size_t) {
    object_header* list = want_list(ctx, args[0], "sort");
    value* items = list_data(list);
    std::stable_sort(items, items + list->length, [&](value a, value b) {
        return value_compare(a, b, ctx.h, ctx.pc) < 0;
    });
    return args[0];
}

value n_reverse(native_context& ctx, const value* args, std::size_t) {
    object_header* list = want_list(ctx, args[0], "reverse");
    value* items = list_data(list);
    std::reverse(items, items + list->length);
    return args[0];
}

value n_index_of(native_context& ctx, const value* args, std::size_t) {
    object_header* o = ctx.h.object_of(args[0]);
    if (o == nullptr) {
        throw vm_error("index_of expects a list or string", ctx.pc);
    }
    if (o->kind == obj_kind::string) {
        return builtin_str_find(args[0], args[1], ctx.h, ctx.pc);
    }
    if (o->kind != obj_kind::list) {
        throw vm_error("index_of expects a list or string", ctx.pc);
    }
    for (std::uint32_t i = 0; i < o->length; ++i) {
        if (value_equal(list_data(o)[i], args[1], ctx.h)) {
            return make_int(i);
        }
    }
    return make_int(-1);
}

// range(end), range(start, end), or range(start, end, step). the count is
// computed with unsigned arithmetic so extreme bounds cannot overflow, then
// the list is filled directly instead of growing one push at a time.
value n_range(native_context& ctx, const value* args, std::size_t argc) {
    std::int64_t start = 0;
    std::int64_t end = 0;
    std::int64_t step = 1;
    if (argc == 1) {
        end = want_int(ctx, args[0], "range");
    } else {
        start = want_int(ctx, args[0], "range");
        end = want_int(ctx, args[1], "range");
        if (argc >= 3) {
            step = want_int(ctx, args[2], "range");
        }
    }
    if (step == 0) {
        throw vm_error("range step must not be zero", ctx.pc);
    }

    std::uint64_t distance = 0;
    std::uint64_t magnitude = 0;
    if (step > 0) {
        magnitude = static_cast<std::uint64_t>(step);
        if (start < end) {
            distance = static_cast<std::uint64_t>(end) -
                       static_cast<std::uint64_t>(start);
        }
    } else {
        magnitude = static_cast<std::uint64_t>(-(step + 1)) + 1;
        if (start > end) {
            distance = static_cast<std::uint64_t>(start) -
                       static_cast<std::uint64_t>(end);
        }
    }
    std::uint64_t count = distance / magnitude;
    if (distance % magnitude != 0) {
        ++count;
    }
    if (count > std::numeric_limits<std::uint32_t>::max()) {
        throw vm_error("range is too large", ctx.pc);
    }

    object_header* list = ctx.h.alloc_list(static_cast<std::size_t>(count));
    value* items = list_data(list);
    std::int64_t current = start;
    for (std::uint64_t i = 0; i < count; ++i) {
        items[i] = make_int(current);
        current += step;
    }
    return make_obj(list);
}

// format(fmt, ...) replaces {} with the next argument and {n} with a chosen
// one. {{ and }} are literal braces. strings are inserted raw, other values use
// the usual formatter, so text stays readable.
value n_format(native_context& ctx, const value* args, std::size_t argc) {
    std::string fmt = want_string(ctx, args[0], "format");
    std::string out;
    std::size_t next = 1;
    for (std::size_t i = 0; i < fmt.size();) {
        char c = fmt[i];
        if (c == '{') {
            if (i + 1 < fmt.size() && fmt[i + 1] == '{') {
                out += '{';
                i += 2;
                continue;
            }
            std::size_t close = fmt.find('}', i + 1);
            if (close == std::string::npos) {
                throw vm_error("format: missing }", ctx.pc);
            }
            std::string inside = fmt.substr(i + 1, close - i - 1);
            std::size_t index = 0;
            if (inside.empty()) {
                index = next++;
            } else {
                for (char digit : inside) {
                    if (digit < '0' || digit > '9') {
                        throw vm_error("format: bad placeholder", ctx.pc);
                    }
                    index = index * 10 + static_cast<std::size_t>(digit - '0');
                    if (index > 1000000) {
                        throw vm_error("format: bad placeholder", ctx.pc);
                    }
                }
                // explicit indexes count values after the format string
                ++index;
            }
            if (index >= argc) {
                throw vm_error("format: argument index out of range", ctx.pc);
            }
            out += text_of(args[index], ctx.h, ctx.pc);
            i = close + 1;
            continue;
        }
        if (c == '}') {
            if (i + 1 < fmt.size() && fmt[i + 1] == '}') {
                out += '}';
                i += 2;
                continue;
            }
            throw vm_error("format: stray }", ctx.pc);
        }
        out += c;
        ++i;
    }
    return make_text(ctx, out);
}

value unary_math(native_context& ctx, value v, double (*fn)(double),
                 const char* name) {
    double x = real_of_value(v, ctx.h, ctx.pc, name);
    return make_real_value(ctx.h, fn(x));
}

value n_sin(native_context& ctx, const value* args, std::size_t) {
    return unary_math(ctx, args[0], std::sin, "sin");
}

value n_cos(native_context& ctx, const value* args, std::size_t) {
    return unary_math(ctx, args[0], std::cos, "cos");
}

value n_tan(native_context& ctx, const value* args, std::size_t) {
    return unary_math(ctx, args[0], std::tan, "tan");
}

value n_log(native_context& ctx, const value* args, std::size_t) {
    return unary_math(ctx, args[0], std::log, "log");
}

value n_exp(native_context& ctx, const value* args, std::size_t) {
    return unary_math(ctx, args[0], std::exp, "exp");
}

value n_atan2(native_context& ctx, const value* args, std::size_t) {
    double y = real_of_value(args[0], ctx.h, ctx.pc, "atan2");
    double x = real_of_value(args[1], ctx.h, ctx.pc, "atan2");
    return make_real_value(ctx.h, std::atan2(y, x));
}

value n_hypot(native_context& ctx, const value* args, std::size_t) {
    double x = real_of_value(args[0], ctx.h, ctx.pc, "hypot");
    double y = real_of_value(args[1], ctx.h, ctx.pc, "hypot");
    return make_real_value(ctx.h, std::hypot(x, y));
}

value n_pi(native_context& ctx, const value*, std::size_t) {
    return make_real_value(ctx.h, 3.14159265358979323846);
}

value n_concat(native_context& ctx, const value* args, std::size_t) {
    object_header* a = want_list(ctx, args[0], "concat");
    object_header* b = want_list(ctx, args[1], "concat");
    std::uint64_t total = static_cast<std::uint64_t>(a->length) + b->length;
    if (total > std::numeric_limits<std::uint32_t>::max()) {
        throw vm_error("concat result is too large", ctx.pc);
    }
    object_header* out = ctx.h.alloc_list(static_cast<std::size_t>(total));
    value* dst = list_data(out);
    for (std::uint32_t i = 0; i < a->length; ++i) {
        dst[i] = list_data(a)[i];
    }
    for (std::uint32_t i = 0; i < b->length; ++i) {
        dst[a->length + i] = list_data(b)[i];
    }
    return make_obj(out);
}

value n_extend(native_context& ctx, const value* args, std::size_t) {
    object_header* a = want_list(ctx, args[0], "extend");
    object_header* b = want_list(ctx, args[1], "extend");
    // copy first so extend(xs, xs) cannot chase a list that grows as it reads
    std::vector<value> items(list_data(b), list_data(b) + b->length);
    for (value v : items) {
        ctx.h.list_push(a, v);
    }
    return args[0];
}

value n_unique(native_context& ctx, const value* args, std::size_t) {
    object_header* a = want_list(ctx, args[0], "unique");
    object_header* out = ctx.h.alloc_list(0);
    for (std::uint32_t i = 0; i < a->length; ++i) {
        value item = list_data(a)[i];
        bool seen = false;
        for (std::uint32_t j = 0; j < out->length; ++j) {
            if (value_equal(list_data(out)[j], item, ctx.h)) {
                seen = true;
                break;
            }
        }
        if (!seen) {
            ctx.h.list_push(out, item);
        }
    }
    return make_obj(out);
}

value n_flatten(native_context& ctx, const value* args, std::size_t) {
    object_header* a = want_list(ctx, args[0], "flatten");
    std::uint64_t total = 0;
    for (std::uint32_t i = 0; i < a->length; ++i) {
        value item = list_data(a)[i];
        object_header* child = ctx.h.object_of(item);
        if (child != nullptr && child->kind == obj_kind::list) {
            total += child->length;
        } else {
            ++total;
        }
        if (total > std::numeric_limits<std::uint32_t>::max()) {
            throw vm_error("flatten result is too large", ctx.pc);
        }
    }
    object_header* out = ctx.h.alloc_list(static_cast<std::size_t>(total));
    value* dst = list_data(out);
    std::uint32_t at = 0;
    for (std::uint32_t i = 0; i < a->length; ++i) {
        value item = list_data(a)[i];
        object_header* child = ctx.h.object_of(item);
        if (child != nullptr && child->kind == obj_kind::list) {
            for (std::uint32_t j = 0; j < child->length; ++j) {
                dst[at++] = list_data(child)[j];
            }
        } else {
            dst[at++] = item;
        }
    }
    return make_obj(out);
}

value n_zip(native_context& ctx, const value* args, std::size_t) {
    object_header* a = want_list(ctx, args[0], "zip");
    object_header* b = want_list(ctx, args[1], "zip");
    std::uint32_t n = std::min(a->length, b->length);
    object_header* out = ctx.h.alloc_list(n);
    for (std::uint32_t i = 0; i < n; ++i) {
        object_header* pair = ctx.h.alloc_list(2);
        list_data(pair)[0] = list_data(a)[i];
        list_data(pair)[1] = list_data(b)[i];
        list_data(out)[i] = make_obj(pair);
    }
    return make_obj(out);
}

value n_sum(native_context& ctx, const value* args, std::size_t) {
    object_header* a = want_list(ctx, args[0], "sum");
    value total = make_int(0);
    for (std::uint32_t i = 0; i < a->length; ++i) {
        total = numeric_add(total, list_data(a)[i], ctx.h, ctx.pc);
    }
    return total;
}

using object_pair = std::pair<const object_header*, const object_header*>;

struct seen_guard {
    std::vector<object_pair>& seen;
    ~seen_guard() { seen.pop_back(); }
};

bool deep_equal_values(native_context& ctx, value a, value b,
                       std::vector<object_pair>& seen, int depth) {
    if (value_equal(a, b, ctx.h)) {
        return true;
    }
    if (depth > 256) {
        throw vm_error("deep_equal nested too deeply", ctx.pc);
    }
    object_header* oa = ctx.h.object_of(a);
    object_header* ob = ctx.h.object_of(b);
    if (oa == nullptr || ob == nullptr || oa->kind != ob->kind) {
        return false;
    }
    object_pair pair{oa, ob};
    if (std::find(seen.begin(), seen.end(), pair) != seen.end()) {
        // already comparing this pair higher up, so treat the cycle as equal
        return true;
    }
    seen.push_back(pair);
    seen_guard guard{seen};

    switch (oa->kind) {
    case obj_kind::list:
        if (oa->length != ob->length) {
            return false;
        }
        for (std::uint32_t i = 0; i < oa->length; ++i) {
            if (!deep_equal_values(ctx, list_data(oa)[i], list_data(ob)[i],
                                   seen, depth + 1)) {
                return false;
            }
        }
        return true;
    case obj_kind::record:
        if (oa->type_id != ob->type_id || oa->length != ob->length) {
            return false;
        }
        for (std::uint32_t i = 0; i < oa->length; ++i) {
            if (!deep_equal_values(ctx, record_data(oa)[i],
                                   record_data(ob)[i], seen, depth + 1)) {
                return false;
            }
        }
        return true;
    case obj_kind::map: {
        const std::uint32_t pairs = oa->length / 2;
        if (pairs != ob->length / 2) {
            return false;
        }
        std::vector<bool> taken(pairs, false);
        for (std::uint32_t i = 0; i < pairs; ++i) {
            bool matched = false;
            for (std::uint32_t j = 0; j < pairs; ++j) {
                if (taken[j]) {
                    continue;
                }
                if (deep_equal_values(ctx, map_data(oa)[2 * i],
                                      map_data(ob)[2 * j], seen, depth + 1) &&
                    deep_equal_values(ctx, map_data(oa)[2 * i + 1],
                                      map_data(ob)[2 * j + 1], seen,
                                      depth + 1)) {
                    taken[j] = true;
                    matched = true;
                    break;
                }
            }
            if (!matched) {
                return false;
            }
        }
        return true;
    }
    default:
        // strings, reals, closures, and cells either compared equal above or
        // are not structural. reals are numbers and were handled by value_equal.
        return false;
    }
}

value n_deep_equal(native_context& ctx, const value* args, std::size_t) {
    std::vector<object_pair> seen;
    return make_bool(deep_equal_values(ctx, args[0], args[1], seen, 0));
}

// plain writes keep the diagnostic and code generation paths out of temporary
// files. print and println always terminate the line, which is awkward for a
// compiler that wants to stream a large c++ unit.
void write_raw(std::ostream& out, native_context& ctx, value v) {
    object_header* obj = ctx.h.object_of(v);
    if (obj != nullptr && obj->kind == obj_kind::string) {
        out.write(string_data(obj), obj->length);
    } else {
        out << format_value(v, ctx.h, ctx.pc, 0);
    }
    out.flush();
}

value n_write(native_context& ctx, const value* args, std::size_t) {
    std::ostream& out = ctx.out != nullptr ? *ctx.out : std::cout;
    write_raw(out, ctx, args[0]);
    return null_value;
}

value n_eprint(native_context& ctx, const value* args, std::size_t) {
    write_raw(std::cerr, ctx, args[0]);
    return null_value;
}

value n_eprintln(native_context& ctx, const value* args, std::size_t) {
    write_raw(std::cerr, ctx, args[0]);
    std::cerr << '\n';
    std::cerr.flush();
    return null_value;
}

const native_entry core_table[] = {
    {"read_file", 1, n_read_file},
    {"write_file", 2, n_write_file},
    {"append_file", 2, n_append_file},
    {"file_exists", 1, n_file_exists},
    {"dir_exists", 1, n_dir_exists},
    {"file_size", 1, n_file_size},
    {"remove_file", 1, n_remove_file},
    {"list_dir", 1, n_list_dir},
    {"args", 0, n_args},
    {"env", 1, n_env},
    {"time_ms", 0, n_time_ms},
    {"sleep_ms", 1, n_sleep_ms},
    {"exit", 1, n_exit},
    {"read_line", 0, n_read_line},
    {"split", 2, n_split},
    {"join", 2, n_join},
    {"sort", 1, n_sort},
    {"reverse", 1, n_reverse},
    {"index_of", 2, n_index_of},
    {"range", 2, n_range, 1, 3},
    {"format", 1, n_format, 1, 16},
    {"sin", 1, n_sin},
    {"cos", 1, n_cos},
    {"tan", 1, n_tan},
    {"atan2", 2, n_atan2},
    {"log", 1, n_log},
    {"exp", 1, n_exp},
    {"hypot", 2, n_hypot},
    {"pi", 0, n_pi},
    {"concat", 2, n_concat},
    {"extend", 2, n_extend},
    {"unique", 1, n_unique},
    {"flatten", 1, n_flatten},
    {"zip", 2, n_zip},
    {"sum", 1, n_sum},
    {"deep_equal", 2, n_deep_equal},
};

constexpr std::size_t core_table_size =
    sizeof(core_table) / sizeof(core_table[0]);

// core natives keep their original ids for older .vxc files. module tables are
// appended after them, so a new native never renumbers an existing one.
static std::vector<native_entry> build_base_natives() {
    std::vector<native_entry> out(core_table, core_table + core_table_size);
    out.insert(out.end(), path_native_table, path_native_table + path_native_count);
    out.insert(out.end(), json_native_table, json_native_table + json_native_count);
    out.insert(out.end(), net_native_table, net_native_table + net_native_count);
    out.insert(out.end(), http_native_table, http_native_table + http_native_count);
    out.insert(out.end(), process_native_table, process_native_table + process_native_count);
    out.insert(out.end(), encoding_native_table, encoding_native_table + encoding_native_count);
    out.insert(out.end(), encoding_extra_native_table, encoding_extra_native_table + encoding_extra_native_count);
    out.insert(out.end(), crypto_native_table, crypto_native_table + crypto_native_count);
    out.insert(out.end(), bits_native_table, bits_native_table + bits_native_count);
    out.insert(out.end(), math_native_table, math_native_table + math_native_count);
    out.insert(out.end(), fs_native_table, fs_native_table + fs_native_count);
    out.insert(out.end(), sys_native_table, sys_native_table + sys_native_count);
    out.insert(out.end(), text_native_table, text_native_table + text_native_count);
    out.insert(out.end(), data_native_table, data_native_table + data_native_count);
    out.insert(out.end(), net_options_native_table, net_options_native_table + net_options_native_count);
    out.insert(out.end(), net_unix_native_table, net_unix_native_table + net_unix_native_count);
    out.insert(out.end(), net_iface_native_table, net_iface_native_table + net_iface_native_count);
    out.insert(out.end(), http_extra_native_table, http_extra_native_table + http_extra_native_count);
    out.insert(out.end(), time_native_table, time_native_table + time_native_count);
    out.insert(out.end(), glob_native_table, glob_native_table + glob_native_count);
    out.insert(out.end(), term_native_table, term_native_table + term_native_count);
    out.insert(out.end(), base85_native_table, base85_native_table + base85_native_count);
    out.insert(out.end(), regex_native_table, regex_native_table + regex_native_count);
    out.insert(out.end(), random_native_table, random_native_table + random_native_count);
    out.insert(out.end(), color_native_table, color_native_table + color_native_count);
    out.insert(out.end(), semver_native_table, semver_native_table + semver_native_count);
    out.insert(out.end(), duration_native_table, duration_native_table + duration_native_count);
    out.insert(out.end(), binary_native_table, binary_native_table + binary_native_count);
    out.insert(out.end(), uuid_native_table, uuid_native_table + uuid_native_count);
    out.insert(out.end(), toml_native_table, toml_native_table + toml_native_count);
    out.insert(out.end(), geo_native_table, geo_native_table + geo_native_count);
    out.insert(out.end(), units_native_table, units_native_table + units_native_count);
    out.insert(out.end(), validate_native_table, validate_native_table + validate_native_count);
    out.insert(out.end(), matrix_native_table, matrix_native_table + matrix_native_count);
    out.insert(out.end(), stats_native_table, stats_native_table + stats_native_count);
    out.insert(out.end(), toml_writer_native_table, toml_writer_native_table + toml_writer_native_count);
    out.insert(out.end(), xml_native_table, xml_native_table + xml_native_count);
    out.insert(out.end(), tar_native_table, tar_native_table + tar_native_count);
    out.insert(out.end(), compress_native_table, compress_native_table + compress_native_count);
    out.insert(out.end(), error_native_table, error_native_table + error_native_count);
    out.insert(out.end(), task_native_table, task_native_table + task_native_count);
    out.insert(out.end(), channel_native_table, channel_native_table + channel_native_count);
    // host output helpers. appended last so existing native ids stay put.
    out.push_back({"write", 1, n_write});
    out.push_back({"eprint", 1, n_eprint});
    out.push_back({"eprintln", 1, n_eprintln});
    return out;
}

static std::mutex& native_mutex() {
    static std::mutex m;
    return m;
}

static std::vector<native_entry>& native_table() {
    static std::vector<native_entry> t = build_base_natives();
    return t;
}

} // namespace

std::size_t native_count() {
    std::lock_guard<std::mutex> lock(native_mutex());
    return native_table().size();
}

const native_entry* native_by_id(std::size_t id) {
    std::lock_guard<std::mutex> lock(native_mutex());
    auto& all = native_table();
    if (id >= all.size()) return nullptr;
    return &all[id];
}

const native_entry* native_by_name(const std::string& name) {
    std::lock_guard<std::mutex> lock(native_mutex());
    for (const auto& entry : native_table()) {
        if (name == entry.name) return &entry;
    }
    return nullptr;
}

bool native_accepts(const native_entry& entry, std::size_t argc) {
    std::size_t low = entry.min_arity == 0 ? entry.arity : entry.min_arity;
    std::size_t high = entry.max_arity == 0 ? entry.arity : entry.max_arity;
    return argc >= low && argc <= high;
}

int native_id(const std::string& name) {
    std::lock_guard<std::mutex> lock(native_mutex());
    auto& all = native_table();
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (name == all[i].name) return static_cast<int>(i);
    }
    return -1;
}

void register_native_entries(std::vector<native_entry> entries) {
    std::lock_guard<std::mutex> lock(native_mutex());
    auto& all = native_table();
    for (auto& e : entries) {
        bool replaced = false;
        for (auto& existing : all) {
            if (std::string(existing.name) == e.name) {
                existing = e;
                replaced = true;
                break;
            }
        }
        if (!replaced) all.push_back(std::move(e));
    }
}

static value unbound_native_stub(native_context& ctx, const value*, std::size_t) {
    throw vm_error("extern native is not bound; register the binding before running", ctx.pc);
}

bool native_is_unbound_stub(native_fn fn) {
    return fn == &unbound_native_stub;
}

bool relocate_native_slots(program& p) {
    if (p.native_names.empty()) return true;

    std::lock_guard<std::mutex> lock(native_mutex());
    auto& all = native_table();
    static std::deque<std::string> stub_names;

    std::size_t at = 0;
    while (at < p.code.size()) {
        const instruction in = decode(p.code.data(), p.code.size(), at);
        if (in.size == 0) return false;
        if (in.code == op::call_native && in.slot < p.native_names.size()) {
            const std::string& name = p.native_names[in.slot];
            if (!name.empty()) {
                std::size_t id = 0;
                bool found = false;
                for (std::size_t i = 0; i < all.size(); ++i) {
                    if (name == all[i].name) {
                        id = i;
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    stub_names.push_back(name);
                    all.push_back({stub_names.back().c_str(), in.argc,
                                   &unbound_native_stub, in.argc, in.argc});
                    id = all.size() - 1;
                }
                p.code[at + 1] = static_cast<std::uint8_t>(id & 0xff);
                p.code[at + 2] = static_cast<std::uint8_t>((id >> 8) & 0xff);
            }
        }
        at += in.size;
    }
    return true;
}

int native_ensure_registered(const std::string& name, std::size_t arity,
                             std::size_t min_arity, std::size_t max_arity) {
    std::lock_guard<std::mutex> lock(native_mutex());
    auto& all = native_table();
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (name == all[i].name) return static_cast<int>(i);
    }
    static std::deque<std::string> stub_names;
    stub_names.push_back(name);
    const char* stable = stub_names.back().c_str();
    all.push_back({stable, arity, &unbound_native_stub, min_arity, max_arity});
    return static_cast<int>(all.size() - 1);
}

} // namespace virex
