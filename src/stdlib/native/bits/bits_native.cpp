#include "stdlib/native/bits/bits_native.h"

#include "stdlib/native/bits/bitops.h"
#include "stdlib/native/native_util.h"

#include <cstdint>
#include <string>
#include <vector>

namespace virex {

namespace {

using native::text;
using native::want_int;
using native::want_text;

constexpr std::uint64_t word_mask = (1ull << 62) - 1;

std::uint64_t want_word(native_context& ctx, const value* args, const char* what) {
    const std::int64_t word = want_int(ctx, args[0], what);
    if (word < 0) {
        throw vm_error(std::string(what) + " expects a non negative int",
                       ctx.pc);
    }
    return static_cast<std::uint64_t>(word);
}

value word_value(native_context& ctx, std::uint64_t word, const char* what) {
    if (word > word_mask) {
        throw vm_error(std::string(what) + ": result does not fit in an int",
                       ctx.pc);
    }
    return make_int(static_cast<std::int64_t>(word));
}

int want_bit(native_context& ctx, value v, const char* what) {
    const std::int64_t bit = want_int(ctx, v, what);
    if (bit < 0 || bit > 61) {
        throw vm_error(std::string(what) + " expects a bit index from 0 to 61",
                       ctx.pc);
    }
    return static_cast<int>(bit);
}

value n_popcount(native_context& ctx, const value* args, std::size_t) {
    return make_int(bits::popcount(want_word(ctx, args, "bits_popcount")));
}

value n_clz(native_context& ctx, const value* args, std::size_t) {
    return make_int(bits::clz(want_word(ctx, args, "bits_clz")));
}

value n_ctz(native_context& ctx, const value* args, std::size_t) {
    return make_int(bits::ctz(want_word(ctx, args, "bits_ctz")));
}

value n_rotl(native_context& ctx, const value* args, std::size_t) {
    const std::uint64_t x = want_word(ctx, args, "bits_rotl");
    const std::int64_t amount = want_int(ctx, args[1], "bits_rotl");
    return word_value(ctx, bits::rotl(x, static_cast<int>(amount)),
                      "bits_rotl");
}

value n_rotr(native_context& ctx, const value* args, std::size_t) {
    const std::uint64_t x = want_word(ctx, args, "bits_rotr");
    const std::int64_t amount = want_int(ctx, args[1], "bits_rotr");
    return word_value(ctx, bits::rotr(x, static_cast<int>(amount)),
                      "bits_rotr");
}

value n_bswap16(native_context& ctx, const value* args, std::size_t) {
    return make_int(
        static_cast<std::int64_t>(bits::bswap16(want_word(ctx, args, "bits_bswap16"))));
}

value n_bswap32(native_context& ctx, const value* args, std::size_t) {
    return make_int(
        static_cast<std::int64_t>(bits::bswap32(want_word(ctx, args, "bits_bswap32"))));
}

value n_bswap64(native_context& ctx, const value* args, std::size_t) {
    return word_value(ctx,
                      bits::bswap64(want_word(ctx, args, "bits_bswap64")),
                      "bits_bswap64");
}

value n_get(native_context& ctx, const value* args, std::size_t) {
    const std::uint64_t x = want_word(ctx, args, "bits_get");
    return make_int((x >> want_bit(ctx, args[1], "bits_get")) & 1u);
}

value n_set(native_context& ctx, const value* args, std::size_t) {
    const std::uint64_t x = want_word(ctx, args, "bits_set");
    const int bit = want_bit(ctx, args[1], "bits_set");
    return word_value(ctx, x | (1ull << bit), "bits_set");
}

value n_clear(native_context& ctx, const value* args, std::size_t) {
    const std::uint64_t x = want_word(ctx, args, "bits_clear");
    const int bit = want_bit(ctx, args[1], "bits_clear");
    return word_value(ctx, x & ~(1ull << bit), "bits_clear");
}

value n_toggle(native_context& ctx, const value* args, std::size_t) {
    const std::uint64_t x = want_word(ctx, args, "bits_toggle");
    const int bit = want_bit(ctx, args[1], "bits_toggle");
    return word_value(ctx, x ^ (1ull << bit), "bits_toggle");
}

value n_pack16(native_context& ctx, const value* args, std::size_t) {
    return text(ctx, bits::pack16(want_word(ctx, args, "bits_pack16")));
}

value n_pack32(native_context& ctx, const value* args, std::size_t) {
    return text(ctx, bits::pack32(want_word(ctx, args, "bits_pack32")));
}

value n_pack64(native_context& ctx, const value* args, std::size_t) {
    return text(ctx, bits::pack64(want_word(ctx, args, "bits_pack64")));
}

value unpack_all(native_context& ctx, const std::string& bytes,
                 std::size_t width, const char* what) {
    if (bytes.size() % width != 0) {
        throw vm_error(std::string(what) + ": input is not a whole number of " +
                           std::to_string(width) + " byte words",
                       ctx.pc);
    }
    std::vector<value> out;
    out.reserve(bytes.size() / width);
    for (std::size_t at = 0; at < bytes.size(); at += width) {
        out.push_back(word_value(ctx, bits::unpack(bytes, at, width), what));
    }
    return native::list(ctx, out);
}

value n_unpack16(native_context& ctx, const value* args, std::size_t) {
    return unpack_all(ctx, want_text(ctx, args[0], "bits_unpack16"), 2,
                      "bits_unpack16");
}

value n_unpack32(native_context& ctx, const value* args, std::size_t) {
    return unpack_all(ctx, want_text(ctx, args[0], "bits_unpack32"), 4,
                      "bits_unpack32");
}

value n_unpack64(native_context& ctx, const value* args, std::size_t) {
    return unpack_all(ctx, want_text(ctx, args[0], "bits_unpack64"), 8,
                      "bits_unpack64");
}

} // namespace

const native_entry bits_native_table[] = {
    {"bits_popcount", 1, n_popcount},
    {"bits_clz", 1, n_clz},
    {"bits_ctz", 1, n_ctz},
    {"bits_rotl", 2, n_rotl},
    {"bits_rotr", 2, n_rotr},
    {"bits_bswap16", 1, n_bswap16},
    {"bits_bswap32", 1, n_bswap32},
    {"bits_bswap64", 1, n_bswap64},
    {"bits_get", 2, n_get},
    {"bits_set", 2, n_set},
    {"bits_clear", 2, n_clear},
    {"bits_toggle", 2, n_toggle},
    {"bits_pack16", 1, n_pack16},
    {"bits_pack32", 1, n_pack32},
    {"bits_pack64", 1, n_pack64},
    {"bits_unpack16", 1, n_unpack16},
    {"bits_unpack32", 1, n_unpack32},
    {"bits_unpack64", 1, n_unpack64},
};

const std::size_t bits_native_count =
    sizeof(bits_native_table) / sizeof(bits_native_table[0]);

} // namespace virex
