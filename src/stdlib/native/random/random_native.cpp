#include "stdlib/native/random/random_native.h"

#include "stdlib/native/crypto/random/random.h"
#include "stdlib/native/native_util.h"

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace virex {

namespace {

using native::list;
using native::real;
using native::want_int;
using native::want_list;
using native::want_real;

struct generator {
    std::uint64_t state[4] = {0, 0, 0, 0};
    bool ready = false;
};

thread_local generator rng;

std::uint64_t rotl(std::uint64_t x, int bits) {
    return (x << bits) | (x >> (64 - bits));
}

std::uint64_t splitmix(std::uint64_t& x) {
    x += 0x9e3779b97f4a7c15ull;
    std::uint64_t z = x;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    return z ^ (z >> 31);
}

void reseed(std::uint64_t seed) {
    std::uint64_t x = seed;
    for (std::uint64_t& word : rng.state) {
        word = splitmix(x);
    }
    rng.ready = true;
}

void ensure_seeded() {
    if (rng.ready) {
        return;
    }
    std::string bytes;
    std::uint64_t seed = 0;
    if (crypto::random_bytes(bytes, sizeof(seed))) {
        for (std::size_t i = 0; i < sizeof(seed); ++i) {
            seed = (seed << 8) |
                   static_cast<unsigned char>(bytes[i]);
        }
    } else {
        const auto now = std::chrono::steady_clock::now().time_since_epoch();
        seed = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(now).count());
        seed ^= reinterpret_cast<std::uintptr_t>(&rng);
    }
    reseed(seed);
}

std::uint64_t next() {
    ensure_seeded();
    const std::uint64_t result = rotl(rng.state[1] * 5, 7) * 9;
    const std::uint64_t t = rng.state[1] << 17;
    rng.state[2] ^= rng.state[0];
    rng.state[3] ^= rng.state[1];
    rng.state[1] ^= rng.state[2];
    rng.state[0] ^= rng.state[3];
    rng.state[2] ^= t;
    rng.state[3] = rotl(rng.state[3], 45);
    return result;
}

std::uint64_t below(std::uint64_t bound) {
    if (bound <= 1) {
        return 0;
    }
    const std::uint64_t threshold = (0 - bound) % bound;
    for (;;) {
        const std::uint64_t draw = next();
        if (draw >= threshold) {
            return draw % bound;
        }
    }
}

value n_seed(native_context& ctx, const value* args, std::size_t) {
    const std::int64_t seed = want_int(ctx, args[0], "random_seed");
    reseed(static_cast<std::uint64_t>(seed));
    return null_value;
}

value n_int(native_context& ctx, const value* args, std::size_t) {
    const std::int64_t low = want_int(ctx, args[0], "random_int");
    const std::int64_t high = want_int(ctx, args[1], "random_int");
    if (low > high) {
        throw vm_error("random_int expects low <= high", ctx.pc);
    }
    const std::uint64_t span =
        static_cast<std::uint64_t>(high) - static_cast<std::uint64_t>(low) + 1;
    // the language range is 63 bit signed, so the span always fits and is
    // never zero; below handles a hypothetical full width word as well
    const std::uint64_t offset = below(span);
    const std::uint64_t result = static_cast<std::uint64_t>(low) + offset;
    return make_int(static_cast<std::int64_t>(result));
}

value n_real(native_context& ctx, const value*, std::size_t) {
    ensure_seeded();
    const std::uint64_t draw = next() >> 11;
    // 53 bits is the mantissa width of a double, so every value is exact
    return real(ctx, static_cast<double>(draw) / 9007199254740992.0);
}

value n_bool(native_context&, const value*, std::size_t) {
    ensure_seeded();
    return make_int((next() & 1u) != 0 ? 1 : 0);
}

value n_shuffle(native_context& ctx, const value* args, std::size_t) {
    object_header* input = want_list(ctx, args[0], "random_shuffle");
    std::vector<value> items(list_data(input), list_data(input) + input->length);
    for (std::size_t i = items.size(); i > 1; --i) {
        const std::size_t pick = static_cast<std::size_t>(below(i));
        std::swap(items[i - 1], items[pick]);
    }
    return list(ctx, items);
}

value n_choice(native_context& ctx, const value* args, std::size_t) {
    object_header* input = want_list(ctx, args[0], "random_choice");
    if (input->length == 0) {
        return null_value;
    }
    const std::size_t pick = static_cast<std::size_t>(below(input->length));
    return list_data(input)[pick];
}

value n_sample(native_context& ctx, const value* args, std::size_t) {
    object_header* input = want_list(ctx, args[0], "random_sample");
    const std::int64_t take = want_int(ctx, args[1], "random_sample");
    if (take < 0) {
        throw vm_error("random_sample expects a non negative count", ctx.pc);
    }
    if (static_cast<std::uint64_t>(take) > input->length) {
        throw vm_error("random_sample expects at most the list length", ctx.pc);
    }
    std::vector<value> items(list_data(input), list_data(input) + input->length);
    const std::size_t count = static_cast<std::size_t>(take);
    for (std::size_t i = 0; i < count; ++i) {
        const std::size_t pick =
            i + static_cast<std::size_t>(below(items.size() - i));
        std::swap(items[i], items[pick]);
    }
    items.resize(count);
    return list(ctx, items);
}

value n_normal(native_context& ctx, const value* args, std::size_t argc) {
    const double mean = argc > 0 ? want_real(ctx, args[0], "random_normal") : 0.0;
    const double deviation =
        argc > 1 ? want_real(ctx, args[1], "random_normal") : 1.0;
    if (deviation < 0.0) {
        throw vm_error("random_normal expects a non negative deviation", ctx.pc);
    }
    ensure_seeded();
    // box muller needs two independent uniform draws in (0, 1]
    double u1 = 0.0;
    double u2 = 0.0;
    do {
        u1 = (static_cast<double>(next() >> 11) + 0.5) / 9007199254740992.0;
        u2 = (static_cast<double>(next() >> 11) + 0.5) / 9007199254740992.0;
    } while (u1 <= 0.0 || u1 > 1.0);
    const double z = std::sqrt(-2.0 * std::log(u1)) *
                     std::cos(6.28318530717958647692 * u2);
    return real(ctx, mean + deviation * z);
}

} // namespace

const native_entry random_native_table[] = {
    {"random_seed", 1, n_seed},
    {"random_int", 2, n_int},
    {"random_real", 0, n_real},
    {"random_bool", 0, n_bool},
    {"random_shuffle", 1, n_shuffle},
    {"random_choice", 1, n_choice},
    {"random_sample", 2, n_sample},
    {"random_normal", 0, n_normal, 0, 2},
};

const std::size_t random_native_count =
    sizeof(random_native_table) / sizeof(random_native_table[0]);

} // namespace virex
