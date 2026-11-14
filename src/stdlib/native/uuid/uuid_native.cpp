#include "stdlib/native/uuid/uuid_native.h"

#include "stdlib/native/native_util.h"

#include <cstddef>
#include <cstdint>
#include <string>

namespace virex {

namespace {

using native::set_text;
using native::text;
using native::want_text;

constexpr std::size_t uuid_bytes = 16;

int hex_digit(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

bool parse(const std::string& source, unsigned char out[uuid_bytes]) {
    std::size_t begin = 0;
    std::size_t end = source.size();
    while (begin < end && (source[begin] == ' ' || source[begin] == '\t')) {
        ++begin;
    }
    while (end > begin &&
           (source[end - 1] == ' ' || source[end - 1] == '\t')) {
        --end;
    }
    if (begin < end && source[begin] == '{' && source[end - 1] == '}') {
        ++begin;
        --end;
    }
    std::size_t count = 0;
    for (std::size_t i = begin; i < end; ++i) {
        if (source[i] == '-') {
            continue;
        }
        const int digit = hex_digit(source[i]);
        if (digit < 0 || count >= uuid_bytes * 2) {
            return false;
        }
        const std::size_t slot = count / 2;
        if (count % 2 == 0) {
            out[slot] = static_cast<unsigned char>(digit << 4);
        } else {
            out[slot] = static_cast<unsigned char>(out[slot] | digit);
        }
        ++count;
    }
    return count == uuid_bytes * 2;
}

std::string format(const unsigned char bytes[uuid_bytes]) {
    static const char digits[] = "0123456789abcdef";
    std::string out;
    out.reserve(36);
    for (std::size_t i = 0; i < uuid_bytes; ++i) {
        if (i == 4 || i == 6 || i == 8 || i == 10) {
            out.push_back('-');
        }
        out.push_back(digits[(bytes[i] >> 4) & 0x0f]);
        out.push_back(digits[bytes[i] & 0x0f]);
    }
    return out;
}

const char* variant_text(unsigned char byte) {
    if ((byte & 0x80) == 0) {
        return "ncs";
    }
    if ((byte & 0xc0) == 0x80) {
        return "rfc4122";
    }
    if ((byte & 0xe0) == 0xc0) {
        return "microsoft";
    }
    return "future";
}

bool all_zero(const unsigned char bytes[uuid_bytes]) {
    for (std::size_t i = 0; i < uuid_bytes; ++i) {
        if (bytes[i] != 0) {
            return false;
        }
    }
    return true;
}

value n_parse(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "uuid_parse");
    unsigned char bytes[uuid_bytes] = {};
    if (!parse(source, bytes)) {
        return null_value;
    }
    object_header* out = ctx.h.alloc_map();
    set_text(ctx, out, "text", text(ctx, format(bytes)));
    set_text(ctx, out, "version", make_int((bytes[6] >> 4) & 0x0f));
    set_text(ctx, out, "variant", text(ctx, variant_text(bytes[8])));
    set_text(ctx, out, "nil", make_int(all_zero(bytes) ? 1 : 0));
    set_text(ctx, out, "bytes",
             text(ctx, std::string(reinterpret_cast<const char*>(bytes),
                                   uuid_bytes)));
    return make_obj(out);
}

value n_valid(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "uuid_valid");
    unsigned char bytes[uuid_bytes] = {};
    return make_int(parse(source, bytes) ? 1 : 0);
}

value n_version(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "uuid_version");
    unsigned char bytes[uuid_bytes] = {};
    if (!parse(source, bytes)) {
        throw vm_error("uuid_version: not a uuid", ctx.pc);
    }
    return make_int((bytes[6] >> 4) & 0x0f);
}

value n_variant(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "uuid_variant");
    unsigned char bytes[uuid_bytes] = {};
    if (!parse(source, bytes)) {
        throw vm_error("uuid_variant: not a uuid", ctx.pc);
    }
    return text(ctx, variant_text(bytes[8]));
}

value n_normalize(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "uuid_normalize");
    unsigned char bytes[uuid_bytes] = {};
    if (!parse(source, bytes)) {
        throw vm_error("uuid_normalize: not a uuid", ctx.pc);
    }
    return text(ctx, format(bytes));
}

value n_nil(native_context& ctx, const value*, std::size_t) {
    static const unsigned char zero[uuid_bytes] = {};
    return text(ctx, format(zero));
}

value n_to_bytes(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "uuid_to_bytes");
    unsigned char bytes[uuid_bytes] = {};
    if (!parse(source, bytes)) {
        throw vm_error("uuid_to_bytes: not a uuid", ctx.pc);
    }
    return text(ctx, std::string(reinterpret_cast<const char*>(bytes),
                                 uuid_bytes));
}

value n_from_bytes(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "uuid_from_bytes");
    if (source.size() != uuid_bytes) {
        throw vm_error("uuid_from_bytes expects exactly sixteen bytes", ctx.pc);
    }
    return text(ctx,
                format(reinterpret_cast<const unsigned char*>(source.data())));
}

} // namespace

const native_entry uuid_native_table[] = {
    {"uuid_parse", 1, n_parse},
    {"uuid_valid", 1, n_valid},
    {"uuid_version", 1, n_version},
    {"uuid_variant", 1, n_variant},
    {"uuid_normalize", 1, n_normalize},
    {"uuid_nil", 0, n_nil},
    {"uuid_to_bytes", 1, n_to_bytes},
    {"uuid_from_bytes", 1, n_from_bytes},
};

const std::size_t uuid_native_count =
    sizeof(uuid_native_table) / sizeof(uuid_native_table[0]);

} // namespace virex
