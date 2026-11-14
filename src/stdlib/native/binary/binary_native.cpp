#include "stdlib/native/binary/binary_native.h"

#include "stdlib/native/native_util.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

namespace virex {

namespace {

using native::list;
using native::real;
using native::text;
using native::want_int;
using native::want_list;
using native::want_real;
using native::want_text;

constexpr std::uint64_t count_limit = 1000000;
constexpr std::int64_t language_max = (static_cast<std::int64_t>(1) << 62) - 1;

struct field {
    char code = 0;
    std::uint64_t count = 1;
};

struct spec {
    bool little = true;
    std::vector<field> fields;
};

bool digit(char c) {
    return c >= '0' && c <= '9';
}

bool fixed(char code) {
    return code != 's';
}

std::size_t width(char code) {
    switch (code) {
    case 'b':
    case 'B':
    case 'x':
        return 1;
    case 'h':
    case 'H':
        return 2;
    case 'i':
    case 'I':
    case 'f':
        return 4;
    case 'q':
    case 'Q':
    case 'd':
        return 8;
    default:
        return 0;
    }
}

spec parse(native_context& ctx, const std::string& format, const char* what) {
    spec out;
    std::size_t at = 0;
    if (at < format.size()) {
        if (format[at] == '<') {
            out.little = true;
            ++at;
        } else if (format[at] == '>' || format[at] == '!') {
            out.little = false;
            ++at;
        }
    }
    while (at < format.size()) {
        if (format[at] == ' ' || format[at] == '\t') {
            ++at;
            continue;
        }
        std::uint64_t count = 0;
        bool counted = false;
        while (at < format.size() && digit(format[at])) {
            counted = true;
            count = count * 10 + static_cast<unsigned>(format[at] - '0');
            if (count > count_limit) {
                throw vm_error(std::string(what) + ": repeat count is too big",
                               ctx.pc);
            }
            ++at;
        }
        if (!counted) {
            count = 1;
        }
        if (count == 0) {
            throw vm_error(std::string(what) + ": repeat count must be positive",
                           ctx.pc);
        }
        if (at >= format.size()) {
            throw vm_error(std::string(what) + ": format ends after a count",
                           ctx.pc);
        }
        const char code = format[at++];
        if (width(code) == 0 && code != 's') {
            throw vm_error(std::string(what) + ": unknown format code", ctx.pc);
        }
        out.fields.push_back({code, count});
    }
    return out;
}

void append(std::string& out, std::uint64_t value, std::size_t bytes,
            bool little) {
    if (little) {
        for (std::size_t i = 0; i < bytes; ++i) {
            out.push_back(static_cast<char>((value >> (8 * i)) & 0xff));
        }
    } else {
        for (std::size_t i = bytes; i > 0; --i) {
            out.push_back(static_cast<char>((value >> (8 * (i - 1))) & 0xff));
        }
    }
}

std::uint64_t take(native_context& ctx, const std::string& data,
                   std::size_t& at, std::size_t bytes, bool little,
                   const char* what) {
    if (bytes > data.size() || at > data.size() - bytes) {
        throw vm_error(std::string(what) + ": input ended early", ctx.pc);
    }
    std::uint64_t value = 0;
    if (little) {
        for (std::size_t i = 0; i < bytes; ++i) {
            value |= static_cast<std::uint64_t>(
                         static_cast<unsigned char>(data[at + i]))
                     << (8 * i);
        }
    } else {
        for (std::size_t i = 0; i < bytes; ++i) {
            value = (value << 8) |
                    static_cast<unsigned char>(data[at + i]);
        }
    }
    at += bytes;
    return value;
}

std::int64_t extended(std::uint64_t value, std::size_t bytes) {
    if (bytes >= 8) {
        return static_cast<std::int64_t>(value);
    }
    const std::uint64_t sign = static_cast<std::uint64_t>(1) << (bytes * 8 - 1);
    if ((value & sign) != 0) {
        value |= ~static_cast<std::uint64_t>(0) << (bytes * 8);
    }
    return static_cast<std::int64_t>(value);
}

void check_range(native_context& ctx, std::int64_t value, std::int64_t low,
                 std::int64_t high, const char* what) {
    if (value < low || value > high) {
        throw vm_error(std::string(what) + ": value does not fit the format",
                       ctx.pc);
    }
}

value n_pack(native_context& ctx, const value* args, std::size_t) {
    const spec format = parse(ctx, want_text(ctx, args[0], "binary_pack"),
                              "binary_pack");
    object_header* values = want_list(ctx, args[1], "binary_pack");

    std::uint64_t needed = 0;
    for (const field& item : format.fields) {
        if (item.code != 'x') {
            needed += item.count;
        }
    }
    if (values->length != needed) {
        throw vm_error("binary_pack expects " + std::to_string(needed) +
                           " values, got " +
                           std::to_string(values->length),
                       ctx.pc);
    }

    std::string out;
    std::uint32_t next = 0;
    for (const field& item : format.fields) {
        for (std::uint64_t i = 0; i < item.count; ++i) {
            const value item_value =
                item.code == 'x' ? null_value : list_data(values)[next++];
            switch (item.code) {
            case 'x':
                out.push_back('\0');
                break;
            case 'b': {
                const std::int64_t v = want_int(ctx, item_value, "binary_pack");
                check_range(ctx, v, -128, 127, "binary_pack");
                append(out, static_cast<std::uint64_t>(v), 1, format.little);
                break;
            }
            case 'B': {
                const std::int64_t v = want_int(ctx, item_value, "binary_pack");
                check_range(ctx, v, 0, 255, "binary_pack");
                append(out, static_cast<std::uint64_t>(v), 1, format.little);
                break;
            }
            case 'h': {
                const std::int64_t v = want_int(ctx, item_value, "binary_pack");
                check_range(ctx, v, -32768, 32767, "binary_pack");
                append(out, static_cast<std::uint64_t>(v), 2, format.little);
                break;
            }
            case 'H': {
                const std::int64_t v = want_int(ctx, item_value, "binary_pack");
                check_range(ctx, v, 0, 65535, "binary_pack");
                append(out, static_cast<std::uint64_t>(v), 2, format.little);
                break;
            }
            case 'i': {
                const std::int64_t v = want_int(ctx, item_value, "binary_pack");
                check_range(ctx, v, std::numeric_limits<std::int32_t>::min(),
                            std::numeric_limits<std::int32_t>::max(),
                            "binary_pack");
                append(out, static_cast<std::uint64_t>(v), 4, format.little);
                break;
            }
            case 'I': {
                const std::int64_t v = want_int(ctx, item_value, "binary_pack");
                check_range(ctx, v, 0, std::numeric_limits<std::uint32_t>::max(),
                            "binary_pack");
                append(out, static_cast<std::uint64_t>(v), 4, format.little);
                break;
            }
            case 'q': {
                const std::int64_t v = want_int(ctx, item_value, "binary_pack");
                append(out, static_cast<std::uint64_t>(v), 8, format.little);
                break;
            }
            case 'Q': {
                const std::int64_t v = want_int(ctx, item_value, "binary_pack");
                check_range(ctx, v, 0, language_max, "binary_pack");
                append(out, static_cast<std::uint64_t>(v), 8, format.little);
                break;
            }
            case 'f': {
                const float v =
                    static_cast<float>(want_real(ctx, item_value, "binary_pack"));
                std::uint32_t bits = 0;
                std::memcpy(&bits, &v, sizeof(bits));
                append(out, bits, 4, format.little);
                break;
            }
            case 'd': {
                const double v = want_real(ctx, item_value, "binary_pack");
                std::uint64_t bits = 0;
                std::memcpy(&bits, &v, sizeof(bits));
                append(out, bits, 8, format.little);
                break;
            }
            case 's': {
                const std::string v =
                    want_text(ctx, item_value, "binary_pack");
                if (v.size() > std::numeric_limits<std::uint32_t>::max()) {
                    throw vm_error("binary_pack: string is too long", ctx.pc);
                }
                append(out, v.size(), 4, format.little);
                out += v;
                break;
            }
            default:
                break;
            }
        }
    }
    return text(ctx, out);
}

value n_unpack(native_context& ctx, const value* args, std::size_t) {
    const spec format = parse(ctx, want_text(ctx, args[0], "binary_unpack"),
                              "binary_unpack");
    const std::string data = want_text(ctx, args[1], "binary_unpack");

    std::vector<value> out;
    std::size_t at = 0;
    for (const field& item : format.fields) {
        for (std::uint64_t i = 0; i < item.count; ++i) {
            switch (item.code) {
            case 'x':
                (void)take(ctx, data, at, 1, format.little, "binary_unpack");
                break;
            case 'b':
                out.push_back(make_int(extended(
                    take(ctx, data, at, 1, format.little, "binary_unpack"), 1)));
                break;
            case 'B':
                out.push_back(make_int(static_cast<std::int64_t>(
                    take(ctx, data, at, 1, format.little, "binary_unpack"))));
                break;
            case 'h':
                out.push_back(make_int(extended(
                    take(ctx, data, at, 2, format.little, "binary_unpack"), 2)));
                break;
            case 'H':
                out.push_back(make_int(static_cast<std::int64_t>(
                    take(ctx, data, at, 2, format.little, "binary_unpack"))));
                break;
            case 'i':
                out.push_back(make_int(extended(
                    take(ctx, data, at, 4, format.little, "binary_unpack"), 4)));
                break;
            case 'I':
                out.push_back(make_int(static_cast<std::int64_t>(
                    take(ctx, data, at, 4, format.little, "binary_unpack"))));
                break;
            case 'q':
                out.push_back(make_int(extended(
                    take(ctx, data, at, 8, format.little, "binary_unpack"), 8)));
                break;
            case 'Q': {
                const std::uint64_t v =
                    take(ctx, data, at, 8, format.little, "binary_unpack");
                if (v > static_cast<std::uint64_t>(language_max)) {
                    throw vm_error(
                        "binary_unpack: unsigned value does not fit an int",
                        ctx.pc);
                }
                out.push_back(make_int(static_cast<std::int64_t>(v)));
                break;
            }
            case 'f': {
                const std::uint32_t bits = static_cast<std::uint32_t>(
                    take(ctx, data, at, 4, format.little, "binary_unpack"));
                float v = 0.0f;
                std::memcpy(&v, &bits, sizeof(v));
                out.push_back(real(ctx, static_cast<double>(v)));
                break;
            }
            case 'd': {
                const std::uint64_t bits =
                    take(ctx, data, at, 8, format.little, "binary_unpack");
                double v = 0.0;
                std::memcpy(&v, &bits, sizeof(v));
                out.push_back(real(ctx, v));
                break;
            }
            case 's': {
                const std::uint32_t size = static_cast<std::uint32_t>(
                    take(ctx, data, at, 4, format.little, "binary_unpack"));
                if (size > data.size() || at > data.size() - size) {
                    throw vm_error("binary_unpack: string runs past the input",
                                   ctx.pc);
                }
                out.push_back(text(ctx, data.substr(at, size)));
                at += size;
                break;
            }
            default:
                break;
            }
        }
    }
    if (at != data.size()) {
        throw vm_error("binary_unpack: trailing bytes after the format", ctx.pc);
    }
    return list(ctx, out);
}

value n_size(native_context& ctx, const value* args, std::size_t) {
    const spec format = parse(ctx, want_text(ctx, args[0], "binary_size"),
                              "binary_size");
    std::uint64_t total = 0;
    for (const field& item : format.fields) {
        if (!fixed(item.code)) {
            throw vm_error("binary_size: string fields have a variable size",
                           ctx.pc);
        }
        total += width(item.code) * item.count;
        if (total > static_cast<std::uint64_t>(language_max)) {
            throw vm_error("binary_size: fixed size is too large", ctx.pc);
        }
    }
    return make_int(static_cast<std::int64_t>(total));
}

} // namespace

const native_entry binary_native_table[] = {
    {"binary_pack", 2, n_pack},
    {"binary_unpack", 2, n_unpack},
    {"binary_size", 1, n_size},
};

const std::size_t binary_native_count =
    sizeof(binary_native_table) / sizeof(binary_native_table[0]);

} // namespace virex
