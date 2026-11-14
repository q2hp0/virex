#include "stdlib/native/crypto/crypto_native.h"

#include "common/checksum.h"
#include "stdlib/native/crypto/hash/hash.h"
#include "stdlib/native/crypto/random/random.h"
#include "stdlib/native/native_util.h"

#include <cstdint>
#include <string>

namespace virex {

namespace {

using native::text;
using native::want_int;
using native::want_text;

constexpr std::int64_t random_limit = 16 * 1024 * 1024;

value n_sha256(native_context& ctx, const value* args, std::size_t) {
    return text(ctx, crypto::to_hex(
                         crypto::sha256(want_text(ctx, args[0], "crypto_sha256"))));
}

value n_sha256_bytes(native_context& ctx, const value* args, std::size_t) {
    return text(ctx, crypto::sha256(want_text(ctx, args[0], "crypto_sha256_bytes")));
}

value n_sha1(native_context& ctx, const value* args, std::size_t) {
    return text(ctx, crypto::to_hex(
                         crypto::sha1(want_text(ctx, args[0], "crypto_sha1"))));
}

value n_hmac_sha256(native_context& ctx, const value* args, std::size_t) {
    const std::string key = want_text(ctx, args[0], "crypto_hmac_sha256");
    const std::string data = want_text(ctx, args[1], "crypto_hmac_sha256");
    return text(ctx, crypto::to_hex(crypto::hmac_sha256(key, data)));
}

value n_crc32(native_context& ctx, const value* args, std::size_t) {
    const std::string data = want_text(ctx, args[0], "crypto_crc32");
    return make_int(static_cast<std::int64_t>(
        crc32_of(data.data(), data.size())));
}

value n_random_bytes(native_context& ctx, const value* args, std::size_t) {
    const std::int64_t count = want_int(ctx, args[0], "crypto_random_bytes");
    if (count < 0 || count > random_limit) {
        throw vm_error("crypto_random_bytes expects 0 to " +
                           std::to_string(random_limit) + " bytes",
                       ctx.pc);
    }
    std::string bytes;
    if (!crypto::random_bytes(bytes, static_cast<std::size_t>(count))) {
        throw vm_error("crypto_random_bytes: no entropy available", ctx.pc);
    }
    return text(ctx, bytes);
}

value n_random_int(native_context& ctx, const value* args, std::size_t) {
    const std::int64_t low = want_int(ctx, args[0], "crypto_random_int");
    const std::int64_t high = want_int(ctx, args[1], "crypto_random_int");
    if (high < low) {
        throw vm_error("crypto_random_int expects min <= max", ctx.pc);
    }
    const std::uint64_t span =
        static_cast<std::uint64_t>(high) - static_cast<std::uint64_t>(low) + 1;
    std::uint64_t pick = 0;
    if (!crypto::random_below(span, pick)) {
        throw vm_error("crypto_random_int: no entropy available", ctx.pc);
    }
    return make_int(static_cast<std::int64_t>(static_cast<std::uint64_t>(low) +
                                              pick));
}

value n_uuid4(native_context& ctx, const value*, std::size_t) {
    const std::string id = crypto::uuid4();
    if (id.empty()) {
        throw vm_error("crypto_uuid4: no entropy available", ctx.pc);
    }
    return text(ctx, id);
}

value n_constant_time_equal(native_context& ctx, const value* args,
                            std::size_t) {
    const std::string a =
        want_text(ctx, args[0], "crypto_constant_time_equal");
    const std::string b =
        want_text(ctx, args[1], "crypto_constant_time_equal");
    unsigned char diff =
        static_cast<unsigned char>(a.size() == b.size() ? 0 : 1);
    const std::size_t count = a.size() < b.size() ? a.size() : b.size();
    for (std::size_t i = 0; i < count; ++i) {
        diff = static_cast<unsigned char>(
            diff | (static_cast<unsigned char>(a[i]) ^
                    static_cast<unsigned char>(b[i])));
    }
    return make_int(diff == 0 ? 1 : 0);
}

} // namespace

const native_entry crypto_native_table[] = {
    {"crypto_sha256", 1, n_sha256},
    {"crypto_sha256_bytes", 1, n_sha256_bytes},
    {"crypto_sha1", 1, n_sha1},
    {"crypto_hmac_sha256", 2, n_hmac_sha256},
    {"crypto_crc32", 1, n_crc32},
    {"crypto_random_bytes", 1, n_random_bytes},
    {"crypto_random_int", 2, n_random_int},
    {"crypto_uuid4", 0, n_uuid4},
    {"crypto_constant_time_equal", 2, n_constant_time_equal},
};

const std::size_t crypto_native_count =
    sizeof(crypto_native_table) / sizeof(crypto_native_table[0]);

} // namespace virex
