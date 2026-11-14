#include "stdlib/native/duration/duration_native.h"

#include "stdlib/native/native_util.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>

namespace virex {

namespace {

using native::set_text;
using native::text;
using native::want_int;
using native::want_text;

constexpr std::int64_t millis_per_second = 1000;
constexpr std::int64_t millis_per_minute = 60 * millis_per_second;
constexpr std::int64_t millis_per_hour = 60 * millis_per_minute;
constexpr std::int64_t millis_per_day = 24 * millis_per_hour;
constexpr std::int64_t millis_per_week = 7 * millis_per_day;

bool space(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

std::string trimmed(const std::string& source) {
    std::size_t begin = 0;
    std::size_t end = source.size();
    while (begin < end && space(source[begin])) {
        ++begin;
    }
    while (end > begin && space(source[end - 1])) {
        --end;
    }
    return source.substr(begin, end - begin);
}

bool digit(char c) {
    return c >= '0' && c <= '9';
}

// reads an unsigned decimal number, including a fractional part. the caller
// decides which unit follows. at least one digit must be present.
bool decimal_at(const std::string& source, std::size_t& at, long double& out) {
    const std::size_t start = at;
    long double value = 0.0L;
    while (at < source.size() && digit(source[at])) {
        value = value * 10.0L + (source[at] - '0');
        ++at;
    }
    if (at == start) {
        return false;
    }
    if (at < source.size() && source[at] == '.') {
        ++at;
        long double scale = 0.1L;
        const std::size_t fraction = at;
        while (at < source.size() && digit(source[at])) {
            value += (source[at] - '0') * scale;
            scale *= 0.1L;
            ++at;
        }
        if (at == fraction) {
            return false;
        }
    }
    out = value;
    return true;
}

// the language int is signed 63 bit, so millisecond totals share that range.
std::int64_t checked_millis(long double value, bool negative,
                            native_context& ctx, const char* what) {
    if (value < 0.0L) {
        throw vm_error(std::string(what) + ": duration must not be negative",
                       ctx.pc);
    }
    const long double limit =
        static_cast<long double>(std::numeric_limits<std::int64_t>::max());
    if (value > limit) {
        throw vm_error(std::string(what) + ": duration is too large", ctx.pc);
    }
    const std::int64_t rounded =
        static_cast<std::int64_t>(std::llround(value));
    return negative ? -rounded : rounded;
}

std::int64_t unit_millis(char unit, bool in_time, native_context& ctx,
                         const char* what) {
    switch (unit) {
    case 'w':
    case 'W':
        if (in_time) {
            throw vm_error(std::string(what) + ": weeks do not belong after T",
                           ctx.pc);
        }
        return millis_per_week;
    case 'd':
    case 'D':
        if (in_time) {
            throw vm_error(std::string(what) + ": days do not belong after T",
                           ctx.pc);
        }
        return millis_per_day;
    case 'h':
    case 'H':
        if (!in_time) {
            throw vm_error(std::string(what) + ": hours require a T marker",
                           ctx.pc);
        }
        return millis_per_hour;
    case 'm':
    case 'M':
        if (!in_time) {
            throw vm_error(std::string(what) +
                               ": calendar months are not a fixed duration",
                           ctx.pc);
        }
        return millis_per_minute;
    case 's':
    case 'S':
        if (!in_time) {
            throw vm_error(std::string(what) + ": seconds require a T marker",
                           ctx.pc);
        }
        return millis_per_second;
    case 'y':
    case 'Y':
        throw vm_error(std::string(what) +
                           ": calendar years are not a fixed duration",
                       ctx.pc);
    default:
        throw vm_error(std::string(what) + ": unknown duration unit", ctx.pc);
    }
}

std::int64_t parse_iso(const std::string& source, native_context& ctx,
                       const char* what) {
    const std::string body = trimmed(source);
    if (body.empty()) {
        throw vm_error(std::string(what) + ": empty duration", ctx.pc);
    }

    std::size_t at = 0;
    bool negative = false;
    if (body[at] == '+' || body[at] == '-') {
        negative = body[at] == '-';
        ++at;
    }
    if (at >= body.size() || (body[at] != 'P' && body[at] != 'p')) {
        throw vm_error(std::string(what) + ": expected a P prefix", ctx.pc);
    }
    ++at;

    long double total = 0.0L;
    bool in_time = false;
    bool saw_component = false;
    bool saw_fraction = false;
    while (at < body.size()) {
        if (saw_fraction) {
            throw vm_error(std::string(what) +
                               ": a fraction must end the duration",
                           ctx.pc);
        }
        if (body[at] == 'T' || body[at] == 't') {
            if (in_time) {
                throw vm_error(std::string(what) + ": duplicate T marker",
                               ctx.pc);
            }
            in_time = true;
            ++at;
            if (at == body.size()) {
                throw vm_error(std::string(what) + ": T needs a time part",
                               ctx.pc);
            }
            continue;
        }
        if (space(body[at])) {
            throw vm_error(std::string(what) +
                               ": spaces are not part of the iso form",
                           ctx.pc);
        }
        long double number = 0.0L;
        const std::size_t number_at = at;
        if (!decimal_at(body, at, number)) {
            throw vm_error(std::string(what) + ": expected a number", ctx.pc);
        }
        if (at >= body.size()) {
            throw vm_error(std::string(what) + ": missing a unit", ctx.pc);
        }
        const char unit = body[at];
        ++at;
        const std::string number_text = body.substr(number_at, at - number_at);
        const bool fraction = number_text.find('.') != std::string::npos;
        const std::int64_t scale = unit_millis(unit, in_time, ctx, what);
        total += number * static_cast<long double>(scale);
        saw_component = true;
        if (fraction) {
            saw_fraction = true;
        }
    }
    if (!saw_component) {
        throw vm_error(std::string(what) + ": no components", ctx.pc);
    }
    return checked_millis(total, negative, ctx, what);
}

// short units are the shape programs usually type: 2d 4h 30m, with or without
// spaces. a unit is required, which keeps a bare number from guessing.
std::int64_t parse_short(const std::string& source, native_context& ctx,
                         const char* what) {
    const std::string body = trimmed(source);
    if (body.empty()) {
        throw vm_error(std::string(what) + ": empty duration", ctx.pc);
    }
    std::size_t at = 0;
    bool negative = false;
    if (body[at] == '+' || body[at] == '-') {
        negative = body[at] == '-';
        ++at;
    }

    long double total = 0.0L;
    bool saw_component = false;
    while (at < body.size()) {
        while (at < body.size() && space(body[at])) {
            ++at;
        }
        if (at == body.size()) {
            break;
        }
        long double number = 0.0L;
        if (!decimal_at(body, at, number)) {
            throw vm_error(std::string(what) + ": expected a number", ctx.pc);
        }
        while (at < body.size() && space(body[at])) {
            ++at;
        }
        if (at >= body.size()) {
            throw vm_error(std::string(what) + ": missing a unit", ctx.pc);
        }
        std::int64_t scale = 0;
        const char first = body[at];
        if ((first == 'm' || first == 'M') && at + 1 < body.size() &&
            (body[at + 1] == 's' || body[at + 1] == 'S')) {
            scale = 1;
            at += 2;
        } else {
            switch (first) {
            case 'w':
            case 'W':
                scale = millis_per_week;
                break;
            case 'd':
            case 'D':
                scale = millis_per_day;
                break;
            case 'h':
            case 'H':
                scale = millis_per_hour;
                break;
            case 'm':
            case 'M':
                scale = millis_per_minute;
                break;
            case 's':
            case 'S':
                scale = millis_per_second;
                break;
            default:
                throw vm_error(std::string(what) + ": unknown duration unit",
                               ctx.pc);
            }
            ++at;
        }
        total += number * static_cast<long double>(scale);
        saw_component = true;
    }
    if (!saw_component) {
        throw vm_error(std::string(what) + ": no components", ctx.pc);
    }
    return checked_millis(total, negative, ctx, what);
}

std::string seconds_text(std::int64_t seconds, std::int64_t millis) {
    std::string out = std::to_string(seconds);
    if (millis != 0) {
        std::string fraction = std::to_string(millis + 1000).substr(1);
        while (!fraction.empty() && fraction.back() == '0') {
            fraction.pop_back();
        }
        out += "." + fraction;
    }
    return out;
}

void split(std::int64_t millis, bool& negative, std::int64_t& days,
           std::int64_t& hours, std::int64_t& minutes, std::int64_t& seconds,
           std::int64_t& fraction) {
    negative = millis < 0;
    std::int64_t value = negative ? -millis : millis;
    days = value / millis_per_day;
    value %= millis_per_day;
    hours = value / millis_per_hour;
    value %= millis_per_hour;
    minutes = value / millis_per_minute;
    value %= millis_per_minute;
    seconds = value / millis_per_second;
    fraction = value % millis_per_second;
}

value n_parse(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "duration_parse");
    const std::string body = trimmed(source);
    std::size_t at = 0;
    if (at < body.size() && (body[at] == '+' || body[at] == '-')) {
        ++at;
    }
    if (at < body.size() && (body[at] == 'P' || body[at] == 'p')) {
        return make_int(parse_iso(source, ctx, "duration_parse"));
    }
    return make_int(parse_short(source, ctx, "duration_parse"));
}

value n_parse_iso(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "duration_parse_iso");
    return make_int(parse_iso(source, ctx, "duration_parse_iso"));
}

value n_format(native_context& ctx, const value* args, std::size_t) {
    const std::int64_t millis = want_int(ctx, args[0], "duration_format");
    bool negative = false;
    std::int64_t days = 0;
    std::int64_t hours = 0;
    std::int64_t minutes = 0;
    std::int64_t seconds = 0;
    std::int64_t fraction = 0;
    split(millis, negative, days, hours, minutes, seconds, fraction);

    std::string out = negative ? "-" : "";
    const struct {
        std::int64_t value;
        const char* suffix;
    } parts[] = {{days, "d"},    {hours, "h"},    {minutes, "m"},
                 {seconds, "s"}, {fraction, "ms"}};
    bool any = false;
    for (const auto& part : parts) {
        if (part.value == 0) {
            continue;
        }
        if (any) {
            out += " ";
        }
        out += std::to_string(part.value) + part.suffix;
        any = true;
    }
    if (!any) {
        out += "0s";
    }
    return text(ctx, out);
}

value n_iso(native_context& ctx, const value* args, std::size_t) {
    const std::int64_t millis = want_int(ctx, args[0], "duration_iso");
    bool negative = false;
    std::int64_t days = 0;
    std::int64_t hours = 0;
    std::int64_t minutes = 0;
    std::int64_t seconds = 0;
    std::int64_t fraction = 0;
    split(millis, negative, days, hours, minutes, seconds, fraction);

    std::string out = negative ? "-P" : "P";
    if (days != 0) {
        out += std::to_string(days) + "D";
    }
    if (hours != 0 || minutes != 0 || seconds != 0 || fraction != 0) {
        out += "T";
        if (hours != 0) {
            out += std::to_string(hours) + "H";
        }
        if (minutes != 0) {
            out += std::to_string(minutes) + "M";
        }
        if (seconds != 0 || fraction != 0) {
            out += seconds_text(seconds, fraction) + "S";
        }
    }
    if (days == 0 && hours == 0 && minutes == 0 && seconds == 0 &&
        fraction == 0) {
        out += "T0S";
    }
    return text(ctx, out);
}

value n_parts(native_context& ctx, const value* args, std::size_t) {
    const std::int64_t millis = want_int(ctx, args[0], "duration_parts");
    bool negative = false;
    std::int64_t days = 0;
    std::int64_t hours = 0;
    std::int64_t minutes = 0;
    std::int64_t seconds = 0;
    std::int64_t fraction = 0;
    split(millis, negative, days, hours, minutes, seconds, fraction);

    object_header* out = ctx.h.alloc_map();
    set_text(ctx, out, "negative", make_int(negative ? 1 : 0));
    set_text(ctx, out, "days", make_int(days));
    set_text(ctx, out, "hours", make_int(hours));
    set_text(ctx, out, "minutes", make_int(minutes));
    set_text(ctx, out, "seconds", make_int(seconds));
    set_text(ctx, out, "milliseconds", make_int(fraction));
    set_text(ctx, out, "total_ms", make_int(millis));
    return make_obj(out);
}

} // namespace

const native_entry duration_native_table[] = {
    {"duration_parse", 1, n_parse},
    {"duration_parse_iso", 1, n_parse_iso},
    {"duration_format", 1, n_format},
    {"duration_iso", 1, n_iso},
    {"duration_parts", 1, n_parts},
};

const std::size_t duration_native_count =
    sizeof(duration_native_table) / sizeof(duration_native_table[0]);

} // namespace virex
