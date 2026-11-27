#ifndef GOCPP_STD_TIME_TIME_HPP
#define GOCPP_STD_TIME_TIME_HPP

namespace gocpp {

// time package. durations are nanoseconds, the same unit go stores in a
// time.Duration.
inline void time_sleep(std::int64_t ns) {
    if (ns > 0) {
        std::this_thread::sleep_for(std::chrono::nanoseconds(ns));
    }
}

// time.Month and time.Weekday are integer types with a String method. the
// wrapper keeps the name available to fmt while == still compares the value.
struct GoMonth {
    int v = 1;
};

inline bool operator==(GoMonth a, GoMonth b) { return a.v == b.v; }

inline bool operator!=(GoMonth a, GoMonth b) { return a.v != b.v; }

inline std::string time_month_string(GoMonth m) {
    static const char* names[12] = { "January", "February", "March", "April",
        "May", "June", "July", "August", "September", "October", "November",
        "December" };
    if (m.v >= 1 && m.v <= 12) {
        return names[m.v - 1];
    }
    return "Month(" + std::to_string(m.v) + ")";
}

inline std::string virex_go_string(const GoMonth& m) {
    return time_month_string(m);
}

inline std::ostream& operator<<(std::ostream& out, const GoMonth& m) {
    out << time_month_string(m);
    return out;
}

struct GoWeekday {
    int v = 0;
};

inline bool operator==(GoWeekday a, GoWeekday b) { return a.v == b.v; }

inline bool operator!=(GoWeekday a, GoWeekday b) { return a.v != b.v; }

inline std::string time_weekday_string(GoWeekday w) {
    static const char* names[7] = { "Sunday", "Monday", "Tuesday",
        "Wednesday", "Thursday", "Friday", "Saturday" };
    if (w.v >= 0 && w.v <= 6) {
        return names[w.v];
    }
    return "Weekday(" + std::to_string(w.v) + ")";
}

inline std::string virex_go_string(const GoWeekday& w) {
    return time_weekday_string(w);
}

inline std::ostream& operator<<(std::ostream& out, const GoWeekday& w) {
    out << time_weekday_string(w);
    return out;
}

// 0001-01-01T00:00:00Z, the go zero time. keeping the offset lets Add, Sub,
// and formatting treat the zero value as a real instant instead of 1970.
inline constexpr std::int64_t time_zero_unix = -62135596800LL;

struct GoTime {
    std::int64_t sec = 0;
    std::int64_t nsec = 0;
    bool local = true;
    bool zero = true;
};

inline bool operator==(const GoTime& a, const GoTime& b) {
    if (a.zero || b.zero) {
        return a.zero && b.zero;
    }
    return a.sec == b.sec && a.nsec == b.nsec;
}

inline bool operator!=(const GoTime& a, const GoTime& b) {
    return !(a == b);
}

inline void time_normalize(std::int64_t& sec, std::int64_t& nsec) {
    std::int64_t carry = nsec / 1000000000LL;
    nsec %= 1000000000LL;
    if (nsec < 0) {
        nsec += 1000000000LL;
        carry -= 1;
    }
    sec += carry;
}

inline GoTime time_make(std::int64_t sec, std::int64_t nsec, bool local) {
    GoTime t;
    time_normalize(sec, nsec);
    t.sec = sec;
    t.nsec = nsec;
    t.local = local;
    t.zero = false;
    return t;
}

inline GoTime time_now() {
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    const auto secs = std::chrono::duration_cast<std::chrono::seconds>(now);
    const auto nanos =
        std::chrono::duration_cast<std::chrono::nanoseconds>(now - secs);
    return time_make(static_cast<std::int64_t>(secs.count()),
                     static_cast<std::int64_t>(nanos.count()), true);
}

inline GoTime time_unix(std::int64_t sec, std::int64_t nsec) {
    return time_make(sec, nsec, true);
}

inline GoTime time_unix_milli(std::int64_t ms) {
    std::int64_t sec = ms / 1000;
    std::int64_t rem = ms % 1000;
    if (rem < 0) {
        rem += 1000;
        sec -= 1;
    }
    return time_make(sec, rem * 1000000LL, true);
}

inline GoTime time_unix_micro(std::int64_t us) {
    std::int64_t sec = us / 1000000;
    std::int64_t rem = us % 1000000;
    if (rem < 0) {
        rem += 1000000;
        sec -= 1;
    }
    return time_make(sec, rem * 1000LL, true);
}

inline bool time_is_zero(const GoTime& t) { return t.zero; }

inline std::int64_t time_unix_seconds(const GoTime& t) {
    return t.zero ? time_zero_unix : t.sec;
}

inline std::int64_t time_saturate(__int128 value) {
    const __int128 hi = static_cast<__int128>(
        std::numeric_limits<std::int64_t>::max());
    const __int128 lo = static_cast<__int128>(
        std::numeric_limits<std::int64_t>::min());
    if (value > hi) {
        return std::numeric_limits<std::int64_t>::max();
    }
    if (value < lo) {
        return std::numeric_limits<std::int64_t>::min();
    }
    return static_cast<std::int64_t>(value);
}

inline std::int64_t time_unix_nano(const GoTime& t) {
    const std::int64_t sec = t.zero ? time_zero_unix : t.sec;
    const std::int64_t nsec = t.zero ? 0 : t.nsec;
    return time_saturate(static_cast<__int128>(sec) * 1000000000LL + nsec);
}

inline std::int64_t time_unix_milli_value(const GoTime& t) {
    const std::int64_t sec = t.zero ? time_zero_unix : t.sec;
    const std::int64_t nsec = t.zero ? 0 : t.nsec;
    return time_saturate(static_cast<__int128>(sec) * 1000LL
                         + nsec / 1000000LL);
}

inline std::int64_t time_unix_micro_value(const GoTime& t) {
    const std::int64_t sec = t.zero ? time_zero_unix : t.sec;
    const std::int64_t nsec = t.zero ? 0 : t.nsec;
    return time_saturate(static_cast<__int128>(sec) * 1000000LL
                         + nsec / 1000LL);
}

inline GoTime time_add(const GoTime& t, std::int64_t d) {
    const std::int64_t sec = t.zero ? time_zero_unix : t.sec;
    const std::int64_t nsec = t.zero ? 0 : t.nsec;
    const std::int64_t total = time_saturate(
        static_cast<__int128>(sec) * 1000000000LL + nsec + d);
    std::int64_t out_sec = total / 1000000000LL;
    std::int64_t out_nsec = total % 1000000000LL;
    if (out_nsec < 0) {
        out_nsec += 1000000000LL;
        out_sec -= 1;
    }
    return time_make(out_sec, out_nsec, t.local);
}

inline std::int64_t time_sub(const GoTime& a, const GoTime& b) {
    const std::int64_t asec = a.zero ? time_zero_unix : a.sec;
    const std::int64_t ansec = a.zero ? 0 : a.nsec;
    const std::int64_t bsec = b.zero ? time_zero_unix : b.sec;
    const std::int64_t bnsec = b.zero ? 0 : b.nsec;
    return time_saturate(static_cast<__int128>(asec - bsec) * 1000000000LL
                         + (ansec - bnsec));
}

inline int time_compare(const GoTime& a, const GoTime& b) {
    const std::int64_t asec = a.zero ? time_zero_unix : a.sec;
    const std::int64_t bsec = b.zero ? time_zero_unix : b.sec;
    if (asec != bsec) {
        return asec < bsec ? -1 : 1;
    }
    const std::int64_t ansec = a.zero ? 0 : a.nsec;
    const std::int64_t bnsec = b.zero ? 0 : b.nsec;
    if (ansec != bnsec) {
        return ansec < bnsec ? -1 : 1;
    }
    return 0;
}

inline bool time_before(const GoTime& a, const GoTime& b) {
    return time_compare(a, b) < 0;
}

inline bool time_after(const GoTime& a, const GoTime& b) {
    return time_compare(a, b) > 0;
}

inline bool time_equal(const GoTime& a, const GoTime& b) {
    return time_compare(a, b) == 0;
}

inline GoTime time_utc(const GoTime& t) {
    GoTime out = t;
    out.local = false;
    return out;
}

inline GoTime time_local(const GoTime& t) {
    GoTime out = t;
    out.local = true;
    return out;
}

// nanoseconds since the zero time (year 1) need 128 bits: the span from year
// 1 to a modern instant already exceeds the int64 nanosecond range.
inline __int128 time_abs_wide(const GoTime& t) {
    const std::int64_t sec = t.zero ? time_zero_unix : t.sec;
    const std::int64_t nsec = t.zero ? 0 : t.nsec;
    return (static_cast<__int128>(sec) - time_zero_unix) * 1000000000LL
        + nsec;
}

inline GoTime time_from_abs_wide(__int128 abs, bool local) {
    __int128 sec = abs / 1000000000LL;
    __int128 nsec = abs % 1000000000LL;
    if (nsec < 0) {
        nsec += 1000000000LL;
        sec -= 1;
    }
    return time_make(time_zero_unix + static_cast<std::int64_t>(sec),
                     static_cast<std::int64_t>(nsec), local);
}

inline GoTime time_truncate(const GoTime& t, std::int64_t d) {
    if (d <= 0) {
        return t;
    }
    const __int128 abs = time_abs_wide(t);
    __int128 r = abs % d;
    if (r < 0) {
        r += d;
    }
    return time_from_abs_wide(abs - r, t.local);
}

inline GoTime time_round(const GoTime& t, std::int64_t d) {
    if (d <= 0) {
        return t;
    }
    const __int128 abs = time_abs_wide(t);
    __int128 r = abs % d;
    if (r < 0) {
        r += d;
    }
    __int128 out = abs - r;
    if (r + r >= d) {
        out += d;
    }
    return time_from_abs_wide(out, t.local);
}

inline std::int64_t time_since(const GoTime& t) {
    return time_sub(time_now(), t);
}

inline std::int64_t time_until(const GoTime& t) {
    return time_sub(t, time_now());
}

// method spellings. the package constructors take integers, so these one
// argument overloads stay unambiguous.
inline std::int64_t time_unix(const GoTime& t) {
    return time_unix_seconds(t);
}

inline std::int64_t time_unix_milli(const GoTime& t) {
    return time_unix_milli_value(t);
}

inline std::int64_t time_unix_micro(const GoTime& t) {
    return time_unix_micro_value(t);
}

// time.Location is only ever UTC or Local in this runtime. the wrapper keeps
// time.Date's last argument typed while still comparing with ==.
struct GoLocation {
    bool local = false;
};

inline bool operator==(GoLocation a, GoLocation b) {
    return a.local == b.local;
}

inline bool operator!=(GoLocation a, GoLocation b) {
    return a.local != b.local;
}

inline std::string time_location_string(GoLocation l) {
    return l.local ? "Local" : "UTC";
}

inline std::string virex_go_string(const GoLocation& l) {
    return time_location_string(l);
}

inline std::ostream& operator<<(std::ostream& out, const GoLocation& l) {
    out << time_location_string(l);
    return out;
}

inline GoTime time_date_value(std::int64_t year, std::int64_t month,
                              std::int64_t day, std::int64_t hour,
                              std::int64_t minute, std::int64_t second,
                              std::int64_t nsec, GoLocation loc) {
    std::tm tm{};
    tm.tm_year = static_cast<int>(year) - 1900;
    tm.tm_mon = static_cast<int>(month) - 1;
    tm.tm_mday = static_cast<int>(day);
    tm.tm_hour = static_cast<int>(hour);
    tm.tm_min = static_cast<int>(minute);
    tm.tm_sec = static_cast<int>(second);
    tm.tm_isdst = -1;
    std::time_t tt = 0;
    if (loc.local) {
        tt = ::mktime(&tm);
    } else {
        tt = ::timegm(&tm);
    }
    return time_make(static_cast<std::int64_t>(tt), nsec, loc.local);
}

inline GoTime time_date_value(std::int64_t year, GoMonth month,
                              std::int64_t day, std::int64_t hour,
                              std::int64_t minute, std::int64_t second,
                              std::int64_t nsec, GoLocation loc) {
    return time_date_value(year, month.v, day, hour, minute, second, nsec,
                           loc);
}

struct GoCivil {
    int year = 1;
    int month = 1;
    int day = 1;
    int hour = 0;
    int minute = 0;
    int second = 0;
    int wday = 0;
    int yday = 1;
    long offset = 0;
    std::string zone = "UTC";
};

inline GoCivil time_civil(const GoTime& t) {
    GoCivil c;
    if (t.zero) {
        return c;
    }
    const std::time_t tt = static_cast<std::time_t>(t.sec);
    std::tm tm{};
    if (t.local) {
        if (::localtime_r(&tt, &tm) == nullptr) {
            return c;
        }
    } else if (::gmtime_r(&tt, &tm) == nullptr) {
        return c;
    }
    c.year = tm.tm_year + 1900;
    c.month = tm.tm_mon + 1;
    c.day = tm.tm_mday;
    c.hour = tm.tm_hour;
    c.minute = tm.tm_min;
    c.second = tm.tm_sec;
    c.wday = tm.tm_wday;
    c.yday = tm.tm_yday + 1;
#if defined(__GLIBC__) || defined(__APPLE__) || defined(__FreeBSD__)
    c.offset = tm.tm_gmtoff;
    if (tm.tm_zone != nullptr && tm.tm_zone[0] != '\0') {
        c.zone = tm.tm_zone;
    }
#endif
    if (!t.local) {
        // go names the UTC location "UTC" even though glibc's gmtime reports
        // the historical abbreviation "GMT".
        c.offset = 0;
        c.zone = "UTC";
    } else if (c.offset == 0) {
        c.zone = "UTC";
    }
    return c;
}

inline std::string time_pad(std::int64_t v, int width) {
    std::string s = std::to_string(v);
    while (static_cast<int>(s.size()) < width) {
        s.insert(s.begin(), '0');
    }
    return s;
}

inline std::string time_offset_text(long off, bool colon, bool hours_only) {
    const char sign = off < 0 ? '-' : '+';
    const long mag = off < 0 ? -off : off;
    const long hours = mag / 3600;
    const long minutes = (mag % 3600) / 60;
    std::string out;
    out.push_back(sign);
    out += time_pad(hours, 2);
    if (!hours_only) {
        if (colon) {
            out.push_back(':');
        }
        out += time_pad(minutes, 2);
    }
    return out;
}

inline std::string time_format(const GoTime& t, const std::string& layout) {
    const GoCivil c = time_civil(t);
    const int hour12 = c.hour % 12 == 0 ? 12 : c.hour % 12;
    std::string out;
    std::size_t i = 0;
    auto at = [&](const char* token) {
        return layout.compare(i, std::strlen(token), token) == 0;
    };
    auto fraction = [&](int digits, bool trim, char sep) {
        std::string f = time_pad(t.zero ? 0 : t.nsec, 9).substr(0, digits);
        if (trim) {
            while (!f.empty() && f.back() == '0') {
                f.pop_back();
            }
        }
        if (!f.empty()) {
            out.push_back(sep);
            out += f;
        }
    };
    while (i < layout.size()) {
        if (at("2006")) {
            out += time_pad(c.year, 4);
            i += 4;
        } else if (at("06")) {
            out += time_pad(c.year % 100, 2);
            i += 2;
        } else if (at("January")) {
            out += time_month_string(GoMonth{ c.month });
            i += 7;
        } else if (at("Jan")) {
            out += time_month_string(GoMonth{ c.month }).substr(0, 3);
            i += 3;
        } else if (at("Monday")) {
            out += time_weekday_string(GoWeekday{ c.wday });
            i += 6;
        } else if (at("Mon")) {
            out += time_weekday_string(GoWeekday{ c.wday }).substr(0, 3);
            i += 3;
        } else if (at("01")) {
            out += time_pad(c.month, 2);
            i += 2;
        } else if (at("02")) {
            out += time_pad(c.day, 2);
            i += 2;
        } else if (at("_2")) {
            std::string d = std::to_string(c.day);
            if (d.size() < 2) {
                d.insert(d.begin(), ' ');
            }
            out += d;
            i += 2;
        } else if (at("002")) {
            out += time_pad(c.yday, 3);
            i += 3;
        } else if (at("__2")) {
            std::string d = std::to_string(c.yday);
            while (d.size() < 3) {
                d.insert(d.begin(), ' ');
            }
            out += d;
            i += 3;
        } else if (at("15")) {
            out += time_pad(c.hour, 2);
            i += 2;
        } else if (at("03")) {
            out += time_pad(hour12, 2);
            i += 2;
        } else if (at("04")) {
            out += time_pad(c.minute, 2);
            i += 2;
        } else if (at("05")) {
            out += time_pad(c.second, 2);
            i += 2;
        } else if (at("PM")) {
            out += c.hour < 12 ? "AM" : "PM";
            i += 2;
        } else if (at("pm")) {
            out += c.hour < 12 ? "am" : "pm";
            i += 2;
        } else if (at(".000000000")) {
            fraction(9, false, '.');
            i += 10;
        } else if (at(".000000")) {
            fraction(6, false, '.');
            i += 7;
        } else if (at(".000")) {
            fraction(3, false, '.');
            i += 4;
        } else if (at(".999999999")) {
            fraction(9, true, '.');
            i += 10;
        } else if (at(".999999")) {
            fraction(6, true, '.');
            i += 7;
        } else if (at(".999")) {
            fraction(3, true, '.');
            i += 4;
        } else if (at(",000000000")) {
            fraction(9, false, ',');
            i += 10;
        } else if (at(",000000")) {
            fraction(6, false, ',');
            i += 7;
        } else if (at(",000")) {
            fraction(3, false, ',');
            i += 4;
        } else if (at(",999999999")) {
            fraction(9, true, ',');
            i += 10;
        } else if (at(",999999")) {
            fraction(6, true, ',');
            i += 7;
        } else if (at(",999")) {
            fraction(3, true, ',');
            i += 4;
        } else if (at("Z07:00")) {
            out += c.offset == 0 ? "Z"
                                 : time_offset_text(c.offset, true, false);
            i += 6;
        } else if (at("Z0700")) {
            out += c.offset == 0 ? "Z"
                                 : time_offset_text(c.offset, false, false);
            i += 5;
        } else if (at("Z07")) {
            out += c.offset == 0 ? "Z"
                                 : time_offset_text(c.offset, false, true);
            i += 3;
        } else if (at("-07:00")) {
            out += time_offset_text(c.offset, true, false);
            i += 6;
        } else if (at("-0700")) {
            out += time_offset_text(c.offset, false, false);
            i += 5;
        } else if (at("-07")) {
            out += time_offset_text(c.offset, false, true);
            i += 3;
        } else if (at("MST")) {
            out += c.zone;
            i += 3;
        } else if (layout[i] == '1') {
            out += std::to_string(c.month);
            i += 1;
        } else if (layout[i] == '2') {
            out += std::to_string(c.day);
            i += 1;
        } else if (layout[i] == '3') {
            out += std::to_string(hour12);
            i += 1;
        } else if (layout[i] == '4') {
            out += std::to_string(c.minute);
            i += 1;
        } else if (layout[i] == '5') {
            out += std::to_string(c.second);
            i += 1;
        } else {
            out.push_back(layout[i]);
            i += 1;
        }
    }
    return out;
}

inline std::string time_string(const GoTime& t) {
    return time_format(t, "2006-01-02 15:04:05.999999999 -0700 MST");
}

inline std::string virex_go_string(const GoTime& t) {
    return time_string(t);
}

inline std::ostream& operator<<(std::ostream& out, const GoTime& t) {
    out << time_string(t);
    return out;
}

// ---------------------------------------------------------------- parsing

// time.Parse follows go's layout scanner: the layout is split into literal
// prefixes and standard value chunks, the literal is matched against the
// value, and each chunk consumes the shape it describes. the code below
// mirrors go's format.go step for step so both the parsed instants and the
// error text agree.

enum {
    tps_none = 0,
    tps_long_month,
    tps_month,
    tps_num_month,
    tps_zero_month,
    tps_long_weekday,
    tps_weekday,
    tps_day,
    tps_under_day,
    tps_zero_day,
    tps_under_yday,
    tps_zero_yday,
    tps_hour,
    tps_hour12,
    tps_zero_hour12,
    tps_minute,
    tps_zero_minute,
    tps_second,
    tps_zero_second,
    tps_long_year,
    tps_year,
    tps_pm,
    tps_lower_pm,
    tps_tz,
    tps_iso_tz,
    tps_iso_seconds_tz,
    tps_iso_short_tz,
    tps_iso_colon_tz,
    tps_iso_colon_seconds_tz,
    tps_num_tz,
    tps_num_seconds_tz,
    tps_num_short_tz,
    tps_num_colon_tz,
    tps_num_colon_seconds_tz,
    tps_frac0,
    tps_frac9
};

struct TimeChunk {
    std::string prefix;
    int std = tps_none;
    std::string suffix;
    int arg = 0;
    char sep = '.';
};

inline std::size_t time_lit_len(const char* s) {
    std::size_t n = 0;
    while (s[n] != '\0') {
        n += 1;
    }
    return n;
}

inline bool time_at(const std::string& s, std::size_t at, const char* lit) {
    const std::size_t n = time_lit_len(lit);
    if (at + n > s.size()) {
        return false;
    }
    return s.compare(at, n, lit) == 0;
}

inline bool time_starts_lower(const std::string& s, std::size_t at) {
    return at < s.size() && s[at] >= 'a' && s[at] <= 'z';
}

inline TimeChunk time_next_chunk(const std::string& layout) {
    TimeChunk out;
    std::size_t i = 0;
    while (i < layout.size()) {
        const char c = layout[i];
        if (c == 'J') {
            if (time_at(layout, i, "Jan")) {
                if (time_at(layout, i, "January")) {
                    out.prefix = layout.substr(0, i);
                    out.std = tps_long_month;
                    out.suffix = layout.substr(i + 7);
                    return out;
                }
                if (!time_starts_lower(layout, i + 3)) {
                    out.prefix = layout.substr(0, i);
                    out.std = tps_month;
                    out.suffix = layout.substr(i + 3);
                    return out;
                }
            }
        } else if (c == 'M') {
            if (time_at(layout, i, "Mon")) {
                if (time_at(layout, i, "Monday")) {
                    out.prefix = layout.substr(0, i);
                    out.std = tps_long_weekday;
                    out.suffix = layout.substr(i + 6);
                    return out;
                }
                if (!time_starts_lower(layout, i + 3)) {
                    out.prefix = layout.substr(0, i);
                    out.std = tps_weekday;
                    out.suffix = layout.substr(i + 3);
                    return out;
                }
            }
            if (time_at(layout, i, "MST")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_tz;
                out.suffix = layout.substr(i + 3);
                return out;
            }
        } else if (c == '0') {
            if (i + 1 < layout.size() && layout[i + 1] >= '1'
                && layout[i + 1] <= '6') {
                static const int map[6] = { tps_zero_month, tps_zero_day,
                    tps_zero_hour12, tps_zero_minute, tps_zero_second,
                    tps_year };
                out.prefix = layout.substr(0, i);
                out.std = map[static_cast<std::size_t>(layout[i + 1] - '1')];
                out.suffix = layout.substr(i + 2);
                return out;
            }
            if (time_at(layout, i, "002")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_zero_yday;
                out.suffix = layout.substr(i + 3);
                return out;
            }
        } else if (c == '1') {
            if (i + 1 < layout.size() && layout[i + 1] == '5') {
                out.prefix = layout.substr(0, i);
                out.std = tps_hour;
                out.suffix = layout.substr(i + 2);
                return out;
            }
            out.prefix = layout.substr(0, i);
            out.std = tps_num_month;
            out.suffix = layout.substr(i + 1);
            return out;
        } else if (c == '2') {
            if (time_at(layout, i, "2006")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_long_year;
                out.suffix = layout.substr(i + 4);
                return out;
            }
            out.prefix = layout.substr(0, i);
            out.std = tps_day;
            out.suffix = layout.substr(i + 1);
            return out;
        } else if (c == '_') {
            if (i + 1 < layout.size() && layout[i + 1] == '2') {
                if (time_at(layout, i + 1, "2006")) {
                    out.prefix = layout.substr(0, i + 1);
                    out.std = tps_long_year;
                    out.suffix = layout.substr(i + 5);
                    return out;
                }
                out.prefix = layout.substr(0, i);
                out.std = tps_under_day;
                out.suffix = layout.substr(i + 2);
                return out;
            }
            if (i + 2 < layout.size() && layout[i + 1] == '_'
                && layout[i + 2] == '2') {
                out.prefix = layout.substr(0, i);
                out.std = tps_under_yday;
                out.suffix = layout.substr(i + 3);
                return out;
            }
        } else if (c == '3') {
            out.prefix = layout.substr(0, i);
            out.std = tps_hour12;
            out.suffix = layout.substr(i + 1);
            return out;
        } else if (c == '4') {
            out.prefix = layout.substr(0, i);
            out.std = tps_minute;
            out.suffix = layout.substr(i + 1);
            return out;
        } else if (c == '5') {
            out.prefix = layout.substr(0, i);
            out.std = tps_second;
            out.suffix = layout.substr(i + 1);
            return out;
        } else if (c == 'P') {
            if (time_at(layout, i, "PM")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_pm;
                out.suffix = layout.substr(i + 2);
                return out;
            }
        } else if (c == 'p') {
            if (time_at(layout, i, "pm")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_lower_pm;
                out.suffix = layout.substr(i + 2);
                return out;
            }
        } else if (c == '-') {
            if (time_at(layout, i, "-070000")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_num_seconds_tz;
                out.suffix = layout.substr(i + 7);
                return out;
            }
            if (time_at(layout, i, "-07:00:00")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_num_colon_seconds_tz;
                out.suffix = layout.substr(i + 9);
                return out;
            }
            if (time_at(layout, i, "-0700")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_num_tz;
                out.suffix = layout.substr(i + 5);
                return out;
            }
            if (time_at(layout, i, "-07:00")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_num_colon_tz;
                out.suffix = layout.substr(i + 6);
                return out;
            }
            if (time_at(layout, i, "-07")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_num_short_tz;
                out.suffix = layout.substr(i + 3);
                return out;
            }
        } else if (c == 'Z') {
            if (time_at(layout, i, "Z070000")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_iso_seconds_tz;
                out.suffix = layout.substr(i + 7);
                return out;
            }
            if (time_at(layout, i, "Z07:00:00")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_iso_colon_seconds_tz;
                out.suffix = layout.substr(i + 9);
                return out;
            }
            if (time_at(layout, i, "Z0700")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_iso_tz;
                out.suffix = layout.substr(i + 5);
                return out;
            }
            if (time_at(layout, i, "Z07:00")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_iso_colon_tz;
                out.suffix = layout.substr(i + 6);
                return out;
            }
            if (time_at(layout, i, "Z07")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_iso_short_tz;
                out.suffix = layout.substr(i + 3);
                return out;
            }
        } else if (c == '.' || c == ',') {
            if (i + 1 < layout.size()
                && (layout[i + 1] == '0' || layout[i + 1] == '9')) {
                const char ch = layout[i + 1];
                std::size_t j = i + 1;
                while (j < layout.size() && layout[j] == ch) {
                    j += 1;
                }
                const bool digit_after = j < layout.size()
                    && layout[j] >= '0' && layout[j] <= '9';
                if (!digit_after) {
                    out.prefix = layout.substr(0, i);
                    out.std = ch == '9' ? tps_frac9 : tps_frac0;
                    out.arg = static_cast<int>(j - (i + 1));
                    out.sep = c;
                    out.suffix = layout.substr(j);
                    return out;
                }
            }
        }
        i += 1;
    }
    out.prefix = layout;
    out.std = tps_none;
    out.suffix = "";
    return out;
}

inline std::string time_cutspace(const std::string& s) {
    std::size_t i = 0;
    while (i < s.size() && s[i] == ' ') {
        i += 1;
    }
    return s.substr(i);
}

inline bool time_skip(const std::string& value_in, const std::string& prefix_in,
                      std::string& value_out) {
    std::string value = value_in;
    std::string prefix = prefix_in;
    while (!prefix.empty()) {
        if (prefix[0] == ' ') {
            if (!value.empty() && value[0] != ' ') {
                value_out = value;
                return false;
            }
            prefix = time_cutspace(prefix);
            value = time_cutspace(value);
            continue;
        }
        if (value.empty() || value[0] != prefix[0]) {
            value_out = value;
            return false;
        }
        prefix = prefix.substr(1);
        value = value.substr(1);
    }
    value_out = value;
    return true;
}

inline std::string time_quote(const std::string& s) {
    static const char* lowerhex = "0123456789abcdef";
    std::string out;
    out.push_back('"');
    std::size_t i = 0;
    while (i < s.size()) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c >= 0x80 || c < ' ') {
            out += "\\x";
            out.push_back(lowerhex[c >> 4]);
            out.push_back(lowerhex[c & 0xf]);
            i += 1;
        } else {
            if (c == '"' || c == '\\') {
                out.push_back('\\');
            }
            out.push_back(static_cast<char>(c));
            i += 1;
        }
    }
    out.push_back('"');
    return out;
}

inline Error time_parse_error(const std::string& layout,
                              const std::string& value,
                              const std::string& layout_elem,
                              const std::string& value_elem,
                              const std::string& message) {
    std::string text;
    if (message.empty()) {
        text = "parsing time " + time_quote(value) + " as "
            + time_quote(layout) + ": cannot parse " + time_quote(value_elem)
            + " as " + time_quote(layout_elem);
    } else {
        text = "parsing time " + time_quote(value) + message;
    }
    return error_from_string(text);
}

inline bool time_match(const std::string& s1, const std::string& s2) {
    std::size_t i = 0;
    while (i < s1.size()) {
        char c1 = s1[i];
        char c2 = s2[i];
        if (c1 != c2) {
            c1 = static_cast<char>(c1 | 32);
            c2 = static_cast<char>(c2 | 32);
            if (c1 != c2 || c1 < 'a' || c1 > 'z') {
                return false;
            }
        }
        i += 1;
    }
    return true;
}

inline bool time_lookup(const char* const* tab, int n,
                        const std::string& value, int& index,
                        std::string& rest) {
    int i = 0;
    while (i < n) {
        const std::string v = tab[i];
        if (value.size() >= v.size()
            && time_match(value.substr(0, v.size()), v)) {
            index = i;
            rest = value.substr(v.size());
            return true;
        }
        i += 1;
    }
    index = -1;
    rest = value;
    return false;
}

inline bool time_is_digit(const std::string& s, std::size_t i) {
    return i < s.size() && s[i] >= '0' && s[i] <= '9';
}

inline bool time_atoi(const std::string& s, std::int64_t& out) {
    std::size_t i = 0;
    bool neg = false;
    if (i < s.size() && (s[i] == '-' || s[i] == '+')) {
        neg = s[i] == '-';
        i += 1;
    }
    if (i >= s.size()) {
        return false;
    }
    std::int64_t x = 0;
    while (i < s.size()) {
        const char c = s[i];
        if (c < '0' || c > '9') {
            return false;
        }
        x = x * 10 + (c - '0');
        i += 1;
    }
    out = neg ? -x : x;
    return true;
}

inline bool time_getnum(const std::string& s, bool fixed, int& out,
                        std::string& rest) {
    if (!time_is_digit(s, 0)) {
        out = 0;
        rest = s;
        return false;
    }
    if (!time_is_digit(s, 1)) {
        if (fixed) {
            out = 0;
            rest = s;
            return false;
        }
        out = s[0] - '0';
        rest = s.substr(1);
        return true;
    }
    out = (s[0] - '0') * 10 + (s[1] - '0');
    rest = s.substr(2);
    return true;
}

inline bool time_getnum3(const std::string& s, bool fixed, int& out,
                         std::string& rest) {
    int n = 0;
    std::size_t i = 0;
    while (i < 3 && time_is_digit(s, i)) {
        n = n * 10 + (s[i] - '0');
        i += 1;
    }
    if (i == 0 || (fixed && i != 3)) {
        out = 0;
        rest = s;
        return false;
    }
    out = n;
    rest = s.substr(i);
    return true;
}

inline bool time_parse_nanoseconds(const std::string& value, int nbytes,
                                   int& ns, std::string& range_err) {
    if (value.empty() || (value[0] != '.' && value[0] != ',')) {
        return false;
    }
    std::string v = value;
    if (nbytes > 10) {
        v = v.substr(0, 10);
        nbytes = 10;
    }
    std::size_t end = static_cast<std::size_t>(nbytes);
    if (end > v.size()) {
        end = v.size();
    }
    if (end <= 1) {
        return false;
    }
    int x = 0;
    std::size_t i = 1;
    while (i < end) {
        const char c = v[i];
        if (c < '0' || c > '9') {
            return false;
        }
        x = x * 10 + (c - '0');
        i += 1;
    }
    ns = x;
    if (ns < 0) {
        range_err = "fractional second";
        return true;
    }
    int scale = 10 - nbytes;
    int k = 0;
    while (k < scale) {
        ns *= 10;
        k += 1;
    }
    return true;
}

inline int time_parse_signed_offset(const std::string& value) {
    if (value.empty()) {
        return 0;
    }
    const char sign = value[0];
    if (sign != '-' && sign != '+') {
        return 0;
    }
    std::size_t i = 1;
    std::uint64_t x = 0;
    while (i < value.size() && value[i] >= '0' && value[i] <= '9') {
        x = x * 10 + static_cast<std::uint64_t>(value[i] - '0');
        i += 1;
    }
    if (i == 1 || x > 23) {
        return 0;
    }
    return static_cast<int>(i);
}

inline int time_parse_gmt(const std::string& value) {
    const std::string rest = value.substr(3);
    if (rest.empty()) {
        return 3;
    }
    return 3 + time_parse_signed_offset(rest);
}

inline int time_parse_zone(const std::string& value, bool& ok) {
    ok = false;
    if (value.size() < 3) {
        return 0;
    }
    if (value.size() >= 4
        && (value.compare(0, 4, "ChST") == 0
            || value.compare(0, 4, "MeST") == 0)) {
        ok = true;
        return 4;
    }
    if (value.compare(0, 3, "GMT") == 0) {
        ok = true;
        return time_parse_gmt(value);
    }
    if (value[0] == '+' || value[0] == '-') {
        const int n = time_parse_signed_offset(value);
        ok = n > 0;
        return n;
    }
    int n_upper = 0;
    while (n_upper < 6 && static_cast<std::size_t>(n_upper) < value.size()) {
        const char c = value[static_cast<std::size_t>(n_upper)];
        if (c < 'A' || c > 'Z') {
            break;
        }
        n_upper += 1;
    }
    if (n_upper == 5) {
        if (value[4] == 'T') {
            ok = true;
            return 5;
        }
    } else if (n_upper == 4) {
        if (value[3] == 'T' || value.compare(0, 4, "WITA") == 0) {
            ok = true;
            return 4;
        }
    } else if (n_upper == 3) {
        ok = true;
        return 3;
    }
    return 0;
}

inline bool time_is_leap(std::int64_t y) {
    return y % 4 == 0 && (y % 100 != 0 || y % 400 == 0);
}

inline int time_days_before(int m) {
    int adj = 0;
    if (m >= 3) {
        adj = -2;
    }
    return (214 * m - 211) / 7 + adj;
}

inline int time_days_in(int m, std::int64_t year) {
    if (m == 2) {
        return time_is_leap(year) ? 29 : 28;
    }
    return 30 + ((m + (m >> 3)) & 1);
}

inline std::tuple<GoTime, Error> time_parse_value(
    const std::string& layout_in, const std::string& value_in,
    bool default_local) {
    const std::string alayout = layout_in;
    const std::string avalue = value_in;
    std::string layout = layout_in;
    std::string value = value_in;
    std::string range_err;
    bool am_set = false;
    bool pm_set = false;

    std::int64_t year = 0;
    int month = -1;
    int day = -1;
    int yday = -1;
    int hour = 0;
    int minute = 0;
    int second = 0;
    int nsec = 0;
    bool have_utc = false;
    std::string zone_name;
    int zone_offset = -1;

    while (true) {
        const TimeChunk ch = time_next_chunk(layout);
        const std::string stdstr = layout.substr(ch.prefix.size(),
            layout.size() - ch.prefix.size() - ch.suffix.size());
        std::string after;
        if (!time_skip(value, ch.prefix, after)) {
            return std::make_tuple(GoTime{},
                time_parse_error(alayout, avalue, ch.prefix, after, ""));
        }
        value = after;
        if (ch.std == tps_none) {
            if (!value.empty()) {
                return std::make_tuple(GoTime{},
                    time_parse_error(alayout, avalue, "", value,
                        ": extra text: " + time_quote(value)));
            }
            break;
        }
        layout = ch.suffix;
        const std::string hold = value;
        bool bad = false;
        const int std = ch.std;

        if (std == tps_year) {
            if (value.size() < 2) {
                bad = true;
            } else {
                const std::string p = value.substr(0, 2);
                value = value.substr(2);
                std::int64_t y = 0;
                if (!time_atoi(p, y)) {
                    bad = true;
                } else {
                    if (y >= 69) {
                        y += 1900;
                    } else {
                        y += 2000;
                    }
                    year = y;
                }
            }
        } else if (std == tps_long_year) {
            if (value.size() < 4 || !time_is_digit(value, 0)) {
                bad = true;
            } else {
                const std::string p = value.substr(0, 4);
                value = value.substr(4);
                std::int64_t y = 0;
                if (!time_atoi(p, y)) {
                    bad = true;
                } else {
                    year = y;
                }
            }
        } else if (std == tps_month || std == tps_long_month) {
            static const char* const short_names[12] = {
                "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
            static const char* const long_names[12] = {
                "January", "February", "March", "April", "May", "June",
                "July", "August", "September", "October", "November",
                "December"};
            const char* const* tab = std == tps_month
                ? short_names : long_names;
            int idx = 0;
            std::string rest;
            if (!time_lookup(tab, 12, value, idx, rest)) {
                bad = true;
            } else {
                month = idx + 1;
                value = rest;
            }
        } else if (std == tps_num_month || std == tps_zero_month) {
            int m = 0;
            std::string rest;
            if (!time_getnum(value, std == tps_zero_month, m, rest)) {
                bad = true;
            } else {
                month = m;
                value = rest;
                if (month <= 0 || month > 12) {
                    range_err = "month";
                }
            }
        } else if (std == tps_weekday || std == tps_long_weekday) {
            static const char* const short_days[7] = {
                "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
            static const char* const long_days[7] = {
                "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday",
                "Friday", "Saturday"};
            const char* const* tab = std == tps_weekday
                ? short_days : long_days;
            int idx = 0;
            std::string rest;
            if (!time_lookup(tab, 7, value, idx, rest)) {
                bad = true;
            } else {
                value = rest;
            }
        } else if (std == tps_day || std == tps_under_day
            || std == tps_zero_day) {
            if (std == tps_under_day && !value.empty() && value[0] == ' ') {
                value = value.substr(1);
            }
            int d = 0;
            std::string rest;
            if (!time_getnum(value, std == tps_zero_day, d, rest)) {
                bad = true;
            } else {
                day = d;
                value = rest;
            }
        } else if (std == tps_under_yday || std == tps_zero_yday) {
            int k = 0;
            while (k < 2) {
                if (std == tps_under_yday && !value.empty()
                    && value[0] == ' ') {
                    value = value.substr(1);
                }
                k += 1;
            }
            int yd = 0;
            std::string rest;
            if (!time_getnum3(value, std == tps_zero_yday, yd, rest)) {
                bad = true;
            } else {
                yday = yd;
                value = rest;
            }
        } else if (std == tps_hour) {
            int h = 0;
            std::string rest;
            if (!time_getnum(value, false, h, rest)) {
                bad = true;
            } else {
                hour = h;
                value = rest;
                if (hour < 0 || hour >= 24) {
                    range_err = "hour";
                }
            }
        } else if (std == tps_hour12 || std == tps_zero_hour12) {
            int h = 0;
            std::string rest;
            if (!time_getnum(value, std == tps_zero_hour12, h, rest)) {
                bad = true;
            } else {
                hour = h;
                value = rest;
                if (hour < 0 || hour > 12) {
                    range_err = "hour";
                }
            }
        } else if (std == tps_minute || std == tps_zero_minute) {
            int m = 0;
            std::string rest;
            if (!time_getnum(value, std == tps_zero_minute, m, rest)) {
                bad = true;
            } else {
                minute = m;
                value = rest;
                if (minute < 0 || minute >= 60) {
                    range_err = "minute";
                }
            }
        } else if (std == tps_second || std == tps_zero_second) {
            int s = 0;
            std::string rest;
            if (!time_getnum(value, std == tps_zero_second, s, rest)) {
                bad = true;
            } else {
                second = s;
                value = rest;
                if (second < 0 || second >= 60) {
                    range_err = "second";
                } else if (value.size() >= 2
                    && (value[0] == '.' || value[0] == ',')
                    && time_is_digit(value, 1)) {
                    const TimeChunk nch = time_next_chunk(layout);
                    if (nch.std != tps_frac0 && nch.std != tps_frac9) {
                        std::size_t n = 2;
                        while (n < value.size() && time_is_digit(value, n)) {
                            n += 1;
                        }
                        std::string re;
                        if (!time_parse_nanoseconds(value,
                            static_cast<int>(n), nsec, re)) {
                            bad = true;
                        } else {
                            if (!re.empty()) {
                                range_err = re;
                            }
                            value = value.substr(n);
                        }
                    }
                }
            }
        } else if (std == tps_pm || std == tps_lower_pm) {
            if (value.size() < 2) {
                bad = true;
            } else {
                const std::string p = value.substr(0, 2);
                value = value.substr(2);
                if (std == tps_pm) {
                    if (p == "PM") {
                        pm_set = true;
                    } else if (p == "AM") {
                        am_set = true;
                    } else {
                        bad = true;
                    }
                } else {
                    if (p == "pm") {
                        pm_set = true;
                    } else if (p == "am") {
                        am_set = true;
                    } else {
                        bad = true;
                    }
                }
            }
        } else if (std == tps_tz) {
            if (value.size() >= 3 && value.compare(0, 3, "UTC") == 0) {
                have_utc = true;
                value = value.substr(3);
            } else {
                bool ok = false;
                const int n = time_parse_zone(value, ok);
                if (!ok) {
                    bad = true;
                } else {
                    zone_name = value.substr(0, static_cast<std::size_t>(n));
                    value = value.substr(static_cast<std::size_t>(n));
                }
            }
        } else if (std == tps_iso_tz || std == tps_iso_seconds_tz
            || std == tps_iso_short_tz || std == tps_iso_colon_tz
            || std == tps_iso_colon_seconds_tz || std == tps_num_tz
            || std == tps_num_seconds_tz || std == tps_num_short_tz
            || std == tps_num_colon_tz || std == tps_num_colon_seconds_tz) {
            const bool is_iso = std == tps_iso_tz || std == tps_iso_seconds_tz
                || std == tps_iso_short_tz || std == tps_iso_colon_tz
                || std == tps_iso_colon_seconds_tz;
            bool handled_z = false;
            if (is_iso && !value.empty() && value[0] == 'Z') {
                value = value.substr(1);
                have_utc = true;
                handled_z = true;
            }
            if (!handled_z) {
                std::string sign;
                std::string hh;
                std::string mi;
                std::string ss;
                if (std == tps_iso_colon_tz || std == tps_num_colon_tz) {
                    if (value.size() < 6) {
                        bad = true;
                    } else if (value[3] != ':') {
                        bad = true;
                    } else {
                        sign = value.substr(0, 1);
                        hh = value.substr(1, 2);
                        mi = value.substr(4, 2);
                        ss = "00";
                        value = value.substr(6);
                    }
                } else if (std == tps_num_short_tz
                    || std == tps_iso_short_tz) {
                    if (value.size() < 3) {
                        bad = true;
                    } else {
                        sign = value.substr(0, 1);
                        hh = value.substr(1, 2);
                        mi = "00";
                        ss = "00";
                        value = value.substr(3);
                    }
                } else if (std == tps_iso_colon_seconds_tz
                    || std == tps_num_colon_seconds_tz) {
                    if (value.size() < 9) {
                        bad = true;
                    } else if (value[3] != ':' || value[6] != ':') {
                        bad = true;
                    } else {
                        sign = value.substr(0, 1);
                        hh = value.substr(1, 2);
                        mi = value.substr(4, 2);
                        ss = value.substr(7, 2);
                        value = value.substr(9);
                    }
                } else if (std == tps_iso_seconds_tz
                    || std == tps_num_seconds_tz) {
                    if (value.size() < 7) {
                        bad = true;
                    } else {
                        sign = value.substr(0, 1);
                        hh = value.substr(1, 2);
                        mi = value.substr(3, 2);
                        ss = value.substr(5, 2);
                        value = value.substr(7);
                    }
                } else {
                    if (value.size() < 5) {
                        bad = true;
                    } else {
                        sign = value.substr(0, 1);
                        hh = value.substr(1, 2);
                        mi = value.substr(3, 2);
                        ss = "00";
                        value = value.substr(5);
                    }
                }
                if (!bad) {
                    int hr = 0;
                    int mm = 0;
                    int se = 0;
                    std::string rest;
                    if (!time_getnum(hh, true, hr, rest)) {
                        bad = true;
                    } else if (!time_getnum(mi, true, mm, rest)) {
                        bad = true;
                    } else if (!time_getnum(ss, true, se, rest)) {
                        bad = true;
                    } else {
                        if (hr > 24) {
                            range_err = "time zone offset hour";
                        }
                        if (mm > 60) {
                            range_err = "time zone offset minute";
                        }
                        if (se > 60) {
                            range_err = "time zone offset second";
                        }
                        zone_offset = (hr * 60 + mm) * 60 + se;
                        if (sign[0] == '+') {
                            // positive offset
                        } else if (sign[0] == '-') {
                            zone_offset = -zone_offset;
                        } else {
                            bad = true;
                        }
                    }
                }
            }
        } else if (std == tps_frac0) {
            const int ndigit = 1 + ch.arg;
            if (static_cast<int>(value.size()) < ndigit) {
                bad = true;
            } else {
                std::string re;
                if (!time_parse_nanoseconds(value, ndigit, nsec, re)) {
                    bad = true;
                } else {
                    if (!re.empty()) {
                        range_err = re;
                    }
                    value = value.substr(static_cast<std::size_t>(ndigit));
                }
            }
        } else if (std == tps_frac9) {
            if (value.size() < 2
                || (value[0] != '.' && value[0] != ',')
                || value[1] < '0' || value[1] > '9') {
                // fractional second omitted
            } else {
                std::size_t i = 0;
                while (i + 1 < value.size() && value[i + 1] >= '0'
                    && value[i + 1] <= '9') {
                    i += 1;
                }
                std::string re;
                if (!time_parse_nanoseconds(value,
                    static_cast<int>(1 + i), nsec, re)) {
                    bad = true;
                } else {
                    if (!re.empty()) {
                        range_err = re;
                    }
                    value = value.substr(1 + i);
                }
            }
        }

        if (!range_err.empty()) {
            return std::make_tuple(GoTime{},
                time_parse_error(alayout, avalue, stdstr, value,
                    ": " + range_err + " out of range"));
        }
        if (bad) {
            return std::make_tuple(GoTime{},
                time_parse_error(alayout, avalue, stdstr, hold, ""));
        }
    }

    if (pm_set && hour < 12) {
        hour += 12;
    } else if (am_set && hour == 12) {
        hour = 0;
    }

    if (yday >= 0) {
        int d = 0;
        int m = 0;
        if (time_is_leap(year)) {
            if (yday == 31 + 29) {
                m = 2;
                d = 29;
            } else if (yday > 31 + 29) {
                yday -= 1;
            }
        }
        if (yday < 1 || yday > 365) {
            return std::make_tuple(GoTime{},
                time_parse_error(alayout, avalue, "", value,
                    ": day-of-year out of range"));
        }
        if (m == 0) {
            m = (yday - 1) / 31 + 1;
            if (time_days_before(m + 1) < yday) {
                m += 1;
            }
            d = yday - time_days_before(m);
        }
        if (month >= 0 && month != m) {
            return std::make_tuple(GoTime{},
                time_parse_error(alayout, avalue, "", value,
                    ": day-of-year does not match month"));
        }
        month = m;
        if (day >= 0 && day != d) {
            return std::make_tuple(GoTime{},
                time_parse_error(alayout, avalue, "", value,
                    ": day-of-year does not match day"));
        }
        day = d;
    } else {
        if (month < 0) {
            month = 1;
        }
        if (day < 0) {
            day = 1;
        }
    }

    if (day < 1 || day > time_days_in(month, year)) {
        return std::make_tuple(GoTime{},
            time_parse_error(alayout, avalue, "", value, ": day out of range"));
    }

    const GoLocation utc{false};
    const GoLocation def{default_local};
    if (have_utc) {
        return std::make_tuple(time_date_value(year, month, day, hour, minute,
            second, nsec, utc), Error{});
    }
    if (zone_offset != -1) {
        GoTime t = time_date_value(year, month, day, hour, minute, second,
            nsec, utc);
        t.sec -= static_cast<std::int64_t>(zone_offset);
        t.local = false;
        return std::make_tuple(t, Error{});
    }
    if (!zone_name.empty()) {
        GoTime t = time_date_value(year, month, day, hour, minute, second,
            nsec, utc);
        t.local = false;
        return std::make_tuple(t, Error{});
    }
    return std::make_tuple(time_date_value(year, month, day, hour, minute,
        second, nsec, def), Error{});
}

inline std::tuple<GoTime, Error> time_parse(const std::string& layout,
                                            const std::string& value) {
    return time_parse_value(layout, value, false);
}

inline std::tuple<GoTime, Error> time_parse_in_location(
    const std::string& layout, const std::string& value, GoLocation loc) {
    return time_parse_value(layout, value, loc.local);
}

inline std::int64_t time_year(const GoTime& t) {
    return time_civil(t).year;
}

inline std::int64_t time_year_day(const GoTime& t) {
    return time_civil(t).yday;
}

inline GoMonth time_month(const GoTime& t) {
    return GoMonth{ time_civil(t).month };
}

inline std::int64_t time_day(const GoTime& t) {
    return time_civil(t).day;
}

inline std::int64_t time_hour(const GoTime& t) {
    return time_civil(t).hour;
}

inline std::int64_t time_minute(const GoTime& t) {
    return time_civil(t).minute;
}

inline std::int64_t time_second(const GoTime& t) {
    return time_civil(t).second;
}

inline std::int64_t time_nanosecond(const GoTime& t) {
    return t.zero ? 0 : t.nsec;
}

inline GoWeekday time_weekday(const GoTime& t) {
    return GoWeekday{ time_civil(t).wday };
}

inline std::tuple<std::int64_t, std::int64_t, std::int64_t> time_clock(
    const GoTime& t) {
    const GoCivil c = time_civil(t);
    return std::make_tuple(static_cast<std::int64_t>(c.hour),
                           static_cast<std::int64_t>(c.minute),
                           static_cast<std::int64_t>(c.second));
}

inline std::tuple<std::int64_t, GoMonth, std::int64_t> time_date(
    const GoTime& t) {
    const GoCivil c = time_civil(t);
    return std::make_tuple(static_cast<std::int64_t>(c.year),
                           GoMonth{ c.month },
                           static_cast<std::int64_t>(c.day));
}

inline std::string time_scale(std::uint64_t value, std::uint64_t unit,
                              int digits) {
    const std::uint64_t whole = value / unit;
    const std::uint64_t rem = value % unit;
    std::string out = std::to_string(whole);
    if (rem != 0) {
        std::string f = time_pad(static_cast<std::int64_t>(rem), digits);
        while (!f.empty() && f.back() == '0') {
            f.pop_back();
        }
        if (!f.empty()) {
            out.push_back('.');
            out += f;
        }
    }
    return out;
}

inline std::string time_duration_string(std::int64_t d) {
    if (d == 0) {
        return "0s";
    }
    const bool neg = d < 0;
    const std::uint64_t u = neg
        ? static_cast<std::uint64_t>(-(d + 1)) + 1
        : static_cast<std::uint64_t>(d);
    std::string out;
    if (u < 1000ULL) {
        out = std::to_string(u) + "ns";
    } else if (u < 1000000ULL) {
        out = time_scale(u, 1000ULL, 3) + "\xC2\xB5s";
    } else if (u < 1000000000ULL) {
        out = time_scale(u, 1000000ULL, 6) + "ms";
    } else {
        const std::uint64_t sec = u / 1000000000ULL;
        const std::uint64_t nsec = u % 1000000000ULL;
        const std::uint64_t hours = sec / 3600;
        const std::uint64_t minutes = (sec % 3600) / 60;
        const std::uint64_t seconds = sec % 60;
        if (hours > 0) {
            out = std::to_string(hours) + "h" + std::to_string(minutes)
                + "m" + std::to_string(seconds);
        } else if (minutes > 0) {
            out = std::to_string(minutes) + "m"
                + std::to_string(seconds);
        } else {
            out = std::to_string(seconds);
        }
        if (nsec != 0) {
            std::string f = time_pad(static_cast<std::int64_t>(nsec), 9);
            while (!f.empty() && f.back() == '0') {
                f.pop_back();
            }
            out.push_back('.');
            out += f;
        }
        out += "s";
    }
    if (neg) {
        out.insert(out.begin(), '-');
    }
    return out;
}

inline double time_duration_hours(std::int64_t d) {
    return static_cast<double>(d) / 3600000000000.0;
}

inline double time_duration_minutes(std::int64_t d) {
    return static_cast<double>(d) / 60000000000.0;
}

inline double time_duration_seconds(std::int64_t d) {
    return static_cast<double>(d) / 1000000000.0;
}

inline std::int64_t time_duration_milliseconds(std::int64_t d) {
    return d / 1000000LL;
}

inline std::int64_t time_duration_microseconds(std::int64_t d) {
    return d / 1000LL;
}

inline std::int64_t time_duration_nanoseconds(std::int64_t d) { return d; }

inline std::int64_t time_duration_abs(std::int64_t d) {
    return d < 0 ? -d : d;
}

inline std::int64_t time_duration_truncate(std::int64_t d, std::int64_t m) {
    if (m <= 0) {
        return d;
    }
    return d - d % m;
}

inline std::int64_t time_duration_round(std::int64_t d, std::int64_t m) {
    if (m <= 0) {
        return d;
    }
    std::int64_t r = d % m;
    if (r == 0) {
        return d;
    }
    if (d < 0) {
        r = -r;
        if (r < m - r) {
            return d + r;
        }
        return d - m + r;
    }
    if (r < m - r) {
        return d - r;
    }
    return d + m - r;
}

inline std::tuple<std::int64_t, Error> time_parse_duration(
    const std::string& s) {
    const std::string orig = s;
    auto invalid = [&]() {
        return std::make_tuple(std::int64_t(0),
                               new_error("time: invalid duration "
                                         + quote_bytes(orig)));
    };
    auto missing_unit = [&]() {
        return std::make_tuple(
            std::int64_t(0),
            new_error("time: missing unit in duration " + quote_bytes(orig)));
    };
    if (s.empty()) {
        return invalid();
    }
    std::size_t i = 0;
    bool neg = false;
    if (s[i] == '+' || s[i] == '-') {
        neg = s[i] == '-';
        i += 1;
    }
    if (i == s.size()) {
        return invalid();
    }
    if (s == "0" || s == "+0" || s == "-0") {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    const __int128 limit = static_cast<__int128>(
        std::numeric_limits<std::int64_t>::max());
    __int128 total = 0;
    while (i < s.size()) {
        const std::size_t start = i;
        __int128 whole = 0;
        while (i < s.size() && s[i] >= '0' && s[i] <= '9') {
            whole = whole * 10 + static_cast<int>(s[i] - '0');
            if (whole > limit) {
                return invalid();
            }
            i += 1;
        }
        const bool pre = i > start;
        __int128 frac = 0;
        __int128 scale = 1;
        bool post = false;
        if (i < s.size() && s[i] == '.') {
            i += 1;
            const std::size_t fs = i;
            while (i < s.size() && s[i] >= '0' && s[i] <= '9') {
                frac = frac * 10 + static_cast<int>(s[i] - '0');
                scale *= 10;
                i += 1;
            }
            post = i > fs;
        }
        if (!pre && !post) {
            return invalid();
        }
        const std::size_t unit_start = i;
        while (i < s.size() && !(s[i] >= '0' && s[i] <= '9')
               && s[i] != '.') {
            i += 1;
        }
        if (i == unit_start) {
            return missing_unit();
        }
        const std::string unit = s.substr(unit_start, i - unit_start);
        std::int64_t mult = 0;
        if (unit == "ns") {
            mult = 1;
        } else if (unit == "us" || unit == "\xC2\xB5s"
                   || unit == "\xCE\xBCs") {
            mult = 1000;
        } else if (unit == "ms") {
            mult = 1000000;
        } else if (unit == "s") {
            mult = 1000000000LL;
        } else if (unit == "m") {
            mult = 60000000000LL;
        } else if (unit == "h") {
            mult = 3600000000000LL;
        } else {
            return std::make_tuple(
                std::int64_t(0),
                new_error("time: unknown unit " + quote_bytes(unit)
                          + " in duration " + quote_bytes(orig)));
        }
        if (whole > limit / mult) {
            return invalid();
        }
        total += whole * mult;
        total += (frac * mult) / scale;
        if (total > limit) {
            return invalid();
        }
    }
    if (neg) {
        total = -total;
    }
    return std::make_tuple(static_cast<std::int64_t>(total), Error{});
}


} // namespace gocpp

#endif // GOCPP_STD_TIME_TIME_HPP
