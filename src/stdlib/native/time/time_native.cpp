#include "stdlib/native/time/time_native.h"

#include "stdlib/native/native_util.h"

#include <chrono>
#include <ctime>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace virex {

namespace {

using native::set_text;
using native::text;
using native::want_int;
using native::want_map;
using native::want_text;

constexpr std::size_t format_limit = 8192;

bool is_leap_year(std::int64_t year) {
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

int month_length(std::int64_t year, std::int64_t month) {
    static const int lengths[] = {31, 28, 31, 30, 31, 30,
                                  31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) {
        return 0;
    }
    if (month == 2 && is_leap_year(year)) {
        return 29;
    }
    return lengths[month - 1];
}

bool broken_down(std::int64_t epoch, bool utc, std::tm& out) {
    const std::time_t t = static_cast<std::time_t>(epoch);
    std::tm* result = utc ? ::gmtime_r(&t, &out) : ::localtime_r(&t, &out);
    return result != nullptr;
}

// the language has no boolean type, so callers pass 0 or 1. the utc flag is
// optional and defaults to true, which keeps formatting deterministic unless
// a program asks for local time on purpose.
bool flag_arg(native_context& ctx, const value* args, std::size_t argc,
              std::size_t at, const char* what) {
    if (argc <= at) {
        return true;
    }
    if (!is_int(args[at])) {
        throw vm_error(std::string(what) + " expects an int flag", ctx.pc);
    }
    return int_of(args[at]) != 0;
}

std::int64_t make_epoch(std::tm& parts, bool utc) {
    return utc ? static_cast<std::int64_t>(::timegm(&parts))
               : static_cast<std::int64_t>(::mktime(&parts));
}

bool map_int(native_context& ctx, object_header* map, const char* key,
             std::int64_t& out) {
    value found = null_value;
    if (!ctx.h.map_get(map, text(ctx, key), found)) {
        return false;
    }
    if (!is_int(found)) {
        throw vm_error(std::string("time_from_parts: ") + key +
                           " must be an int",
                       ctx.pc);
    }
    out = int_of(found);
    return true;
}

std::int64_t optional_int(native_context& ctx, object_header* map,
                          const char* key, std::int64_t fallback) {
    std::int64_t out = 0;
    return map_int(ctx, map, key, out) ? out : fallback;
}

value n_now(native_context&, const value*, std::size_t) {
    return make_int(static_cast<std::int64_t>(std::time(nullptr)));
}

value n_now_ms(native_context&, const value*, std::size_t) {
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    const auto ms =
        std::chrono::duration_cast<std::chrono::milliseconds>(now).count();
    return make_int(static_cast<std::int64_t>(ms));
}

value n_format(native_context& ctx, const value* args, std::size_t argc) {
    const std::int64_t epoch = want_int(ctx, args[0], "time_format");
    const std::string pattern = want_text(ctx, args[1], "time_format");
    const bool utc = flag_arg(ctx, args, argc, 2, "time_format");
    std::tm parts{};
    if (!broken_down(epoch, utc, parts)) {
        throw vm_error("time_format: timestamp is out of range", ctx.pc);
    }
    if (pattern.size() > format_limit) {
        throw vm_error("time_format: format is too long", ctx.pc);
    }
    char buffer[format_limit];
    const std::size_t n = std::strftime(buffer, sizeof(buffer),
                                        pattern.c_str(), &parts);
    if (n == 0 && !pattern.empty()) {
        throw vm_error("time_format: format produced no output", ctx.pc);
    }
    return text(ctx, std::string(buffer, n));
}

value n_parse(native_context& ctx, const value* args, std::size_t argc) {
    const std::string source = want_text(ctx, args[0], "time_parse");
    const std::string pattern = want_text(ctx, args[1], "time_parse");
    const bool utc = flag_arg(ctx, args, argc, 2, "time_parse");
    std::tm parts{};
    parts.tm_isdst = -1;
    char* end = ::strptime(source.c_str(), pattern.c_str(), &parts);
    if (end == nullptr) {
        return null_value;
    }
    while (*end == ' ' || *end == '\t' || *end == '\n' || *end == '\r') {
        ++end;
    }
    if (*end != '\0') {
        return null_value;
    }
    return make_int(make_epoch(parts, utc));
}

value n_parts(native_context& ctx, const value* args, std::size_t argc) {
    const std::int64_t epoch = want_int(ctx, args[0], "time_parts");
    const bool utc = flag_arg(ctx, args, argc, 1, "time_parts");
    std::tm parts{};
    if (!broken_down(epoch, utc, parts)) {
        throw vm_error("time_parts: timestamp is out of range", ctx.pc);
    }
    object_header* out = ctx.h.alloc_map();
    set_text(ctx, out, "year", make_int(parts.tm_year + 1900));
    set_text(ctx, out, "month", make_int(parts.tm_mon + 1));
    set_text(ctx, out, "day", make_int(parts.tm_mday));
    set_text(ctx, out, "hour", make_int(parts.tm_hour));
    set_text(ctx, out, "minute", make_int(parts.tm_min));
    set_text(ctx, out, "second", make_int(parts.tm_sec));
    set_text(ctx, out, "weekday", make_int(parts.tm_wday));
    set_text(ctx, out, "yearday", make_int(parts.tm_yday));
    return make_obj(out);
}

value n_from_parts(native_context& ctx, const value* args, std::size_t argc) {
    object_header* map = want_map(ctx, args[0], "time_from_parts");
    const bool utc = flag_arg(ctx, args, argc, 1, "time_from_parts");

    std::int64_t year = 0;
    std::int64_t month = 0;
    std::int64_t day = 0;
    if (!map_int(ctx, map, "year", year) || !map_int(ctx, map, "month", month) ||
        !map_int(ctx, map, "day", day)) {
        throw vm_error("time_from_parts: year, month and day are required",
                       ctx.pc);
    }
    const std::int64_t hour = optional_int(ctx, map, "hour", 0);
    const std::int64_t minute = optional_int(ctx, map, "minute", 0);
    const std::int64_t second = optional_int(ctx, map, "second", 0);

    if (year < 1 || year > 9999) {
        throw vm_error("time_from_parts: year is out of range", ctx.pc);
    }
    if (month < 1 || month > 12) {
        throw vm_error("time_from_parts: month is out of range", ctx.pc);
    }
    if (day < 1 || day > month_length(year, month)) {
        throw vm_error("time_from_parts: day is out of range", ctx.pc);
    }
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 ||
        second > 59) {
        throw vm_error("time_from_parts: time is out of range", ctx.pc);
    }

    std::tm parts{};
    parts.tm_year = static_cast<int>(year - 1900);
    parts.tm_mon = static_cast<int>(month - 1);
    parts.tm_mday = static_cast<int>(day);
    parts.tm_hour = static_cast<int>(hour);
    parts.tm_min = static_cast<int>(minute);
    parts.tm_sec = static_cast<int>(second);
    parts.tm_isdst = -1;
    return make_int(make_epoch(parts, utc));
}

value n_iso(native_context& ctx, const value* args, std::size_t) {
    const std::int64_t epoch = want_int(ctx, args[0], "time_iso");
    std::tm parts{};
    if (!broken_down(epoch, true, parts)) {
        throw vm_error("time_iso: timestamp is out of range", ctx.pc);
    }
    char buffer[32];
    const int n = std::snprintf(buffer, sizeof(buffer),
                                "%04d-%02d-%02dT%02d:%02d:%02dZ",
                                parts.tm_year + 1900, parts.tm_mon + 1,
                                parts.tm_mday, parts.tm_hour, parts.tm_min,
                                parts.tm_sec);
    if (n <= 0 || static_cast<std::size_t>(n) >= sizeof(buffer)) {
        throw vm_error("time_iso: timestamp is out of range", ctx.pc);
    }
    return text(ctx, std::string(buffer, static_cast<std::size_t>(n)));
}

value n_parse_iso(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "time_parse_iso");
    int year = 0;
    int month = 0;
    int day = 0;
    int hour = 0;
    int minute = 0;
    int second = 0;
    char tail[8] = {};
    const int fields = std::sscanf(source.c_str(), "%d-%d-%dT%d:%d:%d%7s",
                                   &year, &month, &day, &hour, &minute,
                                   &second, tail);
    bool with_time = false;
    if (fields == 7) {
        if (std::strcmp(tail, "Z") != 0) {
            return null_value;
        }
        with_time = true;
    } else if (fields == 3) {
        // a bare calendar date is read as midnight utc
    } else {
        return null_value;
    }
    if (!with_time) {
        hour = 0;
        minute = 0;
        second = 0;
    }
    if (year < 1 || year > 9999 || month < 1 || month > 12 || day < 1 ||
        day > month_length(year, month) || hour < 0 || hour > 23 ||
        minute < 0 || minute > 59 || second < 0 || second > 59) {
        return null_value;
    }
    std::tm parts{};
    parts.tm_year = year - 1900;
    parts.tm_mon = month - 1;
    parts.tm_mday = day;
    parts.tm_hour = hour;
    parts.tm_min = minute;
    parts.tm_sec = second;
    parts.tm_isdst = 0;
    return make_int(static_cast<std::int64_t>(::timegm(&parts)));
}

value n_days_in_month(native_context& ctx, const value* args, std::size_t) {
    const std::int64_t year = want_int(ctx, args[0], "time_days_in_month");
    const std::int64_t month = want_int(ctx, args[1], "time_days_in_month");
    if (month < 1 || month > 12) {
        throw vm_error("time_days_in_month: month is out of range", ctx.pc);
    }
    return make_int(month_length(year, month));
}

value n_leap(native_context& ctx, const value* args, std::size_t) {
    const std::int64_t year = want_int(ctx, args[0], "time_leap");
    return make_int(is_leap_year(year) ? 1 : 0);
}

value n_zone_offset(native_context& ctx, const value*, std::size_t) {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    if (::localtime_r(&now, &local) == nullptr) {
        throw vm_error("time_zone_offset: cannot read local time", ctx.pc);
    }
    const std::int64_t local_as_utc =
        static_cast<std::int64_t>(::timegm(&local));
    return make_int(local_as_utc - static_cast<std::int64_t>(now));
}

value n_add_seconds(native_context& ctx, const value* args, std::size_t) {
    const std::int64_t epoch = want_int(ctx, args[0], "time_add_seconds");
    const std::int64_t seconds = want_int(ctx, args[1], "time_add_seconds");
    return make_int(epoch + seconds);
}

} // namespace

const native_entry time_native_table[] = {
    {"time_now", 0, n_now},
    {"time_now_ms", 0, n_now_ms},
    {"time_format", 2, n_format, 2, 3},
    {"time_parse", 2, n_parse, 2, 3},
    {"time_parts", 1, n_parts, 1, 2},
    {"time_from_parts", 1, n_from_parts, 1, 2},
    {"time_iso", 1, n_iso},
    {"time_parse_iso", 1, n_parse_iso},
    {"time_days_in_month", 2, n_days_in_month},
    {"time_leap", 1, n_leap},
    {"time_zone_offset", 0, n_zone_offset},
    {"time_add_seconds", 2, n_add_seconds},
};

const std::size_t time_native_count =
    sizeof(time_native_table) / sizeof(time_native_table[0]);

} // namespace virex
