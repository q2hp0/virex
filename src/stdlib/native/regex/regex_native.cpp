#include "stdlib/native/regex/regex_native.h"

#include "stdlib/native/native_util.h"

#include <regex.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace virex {

namespace {

using native::list;
using native::list_of_text;
using native::text;
using native::want_int;
using native::want_text;

constexpr std::size_t group_limit = 10;
constexpr std::size_t match_limit = 10000;
constexpr std::size_t max_pattern_len = 16 * 1024;
constexpr std::size_t max_subject_len = 1024 * 1024;

// POSIX regex (regcomp/regexec) provides no portable execution budget or
// cancellation. Pattern and subject length caps bound the most obvious inputs,
// but pathological expressions can still be expensive within those limits;
// there is no hard time or step limit here.

struct compiled {
    regex_t regex{};
    bool ready = false;

    ~compiled() {
        if (ready) {
            ::regfree(&regex);
        }
    }

    compiled() = default;
    compiled(const compiled&) = delete;
    compiled& operator=(const compiled&) = delete;
};

std::string error_text(const regex_t& regex, int code) {
    const std::size_t size = ::regerror(code, &regex, nullptr, 0);
    std::string out(size, '\0');
    if (size > 0) {
        ::regerror(code, &regex, out.data(), size);
        while (!out.empty() && out.back() == '\0') {
            out.pop_back();
        }
    }
    if (out.empty()) {
        out = "invalid pattern";
    }
    return out;
}

void check_pattern(native_context& ctx, const std::string& pattern,
                   const char* what) {
    if (pattern.size() > max_pattern_len) {
        throw vm_error(std::string(what) + ": pattern too long", ctx.pc);
    }
    if (pattern.find('\0') != std::string::npos) {
        throw vm_error(std::string(what) + ": pattern contains a null byte", ctx.pc);
    }
}

void check_subject(native_context& ctx, const std::string& subject,
                   const char* what) {
    if (subject.size() > max_subject_len) {
        throw vm_error(std::string(what) + ": subject too long", ctx.pc);
    }
}

void compile(native_context& ctx, compiled& out, const std::string& pattern,
             int flags, const char* what) {
    check_pattern(ctx, pattern, what);
    int options = REG_EXTENDED;
    if ((flags & 1) != 0) {
        options |= REG_ICASE;
    }
    if ((flags & 2) != 0) {
        options |= REG_NEWLINE;
    }
    const int code = ::regcomp(&out.regex, pattern.c_str(), options);
    if (code != 0) {
        throw vm_error(std::string(what) + ": " + error_text(out.regex, code),
                       ctx.pc);
    }
    out.ready = true;
}

int flags_at(native_context& ctx, const value* args, std::size_t argc,
             std::size_t at, const char* what) {
    if (argc <= at) {
        return 0;
    }
    const std::int64_t flags = want_int(ctx, args[at], what);
    if (flags < 0 || flags > 3) {
        throw vm_error(std::string(what) + ": flags must be between 0 and 3",
                       ctx.pc);
    }
    return static_cast<int>(flags);
}

value match_map(native_context& ctx, const std::string& subject,
                const regmatch_t* groups, std::size_t count) {
    object_header* out = ctx.h.alloc_map();
    const regmatch_t first = groups[0];
    native::set_text(ctx, out, "match",
                     text(ctx, subject.substr(static_cast<std::size_t>(first.rm_so),
                                              static_cast<std::size_t>(first.rm_eo -
                                                                       first.rm_so))));
    native::set_text(ctx, out, "start", make_int(first.rm_so));
    native::set_text(ctx, out, "end", make_int(first.rm_eo));

    std::vector<value> captured;
    captured.reserve(count > 0 ? count - 1 : 0);
    for (std::size_t i = 1; i < count; ++i) {
        if (groups[i].rm_so < 0) {
            captured.push_back(null_value);
        } else {
            captured.push_back(text(
                ctx, subject.substr(static_cast<std::size_t>(groups[i].rm_so),
                                    static_cast<std::size_t>(groups[i].rm_eo -
                                                             groups[i].rm_so))));
        }
    }
    native::set_text(ctx, out, "groups", list(ctx, captured));
    return make_obj(out);
}

bool execute(regex_t& regex, const std::string& subject, std::size_t offset,
             regmatch_t* groups, std::size_t count) {
#ifdef REG_STARTEND
    groups[0].rm_so = static_cast<regoff_t>(offset);
    groups[0].rm_eo = static_cast<regoff_t>(subject.size());
    const int flags = REG_STARTEND | (offset > 0 ? REG_NOTBOL : 0);
    return ::regexec(&regex, subject.data(), count, groups, flags) == 0;
#else
    const std::string tail = subject.substr(offset);
    const int flags = offset > 0 ? REG_NOTBOL : 0;
    if (::regexec(&regex, tail.c_str(), count, groups, flags) != 0) {
        return false;
    }
    for (std::size_t i = 0; i < count; ++i) {
        if (groups[i].rm_so >= 0) {
            groups[i].rm_so += static_cast<regoff_t>(offset);
            groups[i].rm_eo += static_cast<regoff_t>(offset);
        }
    }
    return true;
#endif
}

value n_match(native_context& ctx, const value* args, std::size_t argc) {
    const std::string pattern = want_text(ctx, args[0], "regex_match");
    const std::string subject = want_text(ctx, args[1], "regex_match");
    const int flags = flags_at(ctx, args, argc, 2, "regex_match");
    check_subject(ctx, subject, "regex_match");
    compiled re;
    compile(ctx, re, pattern, flags, "regex_match");
    regmatch_t groups[1] = {};
    return make_int(execute(re.regex, subject, 0, groups, 1) ? 1 : 0);
}

value n_valid(native_context& ctx, const value* args, std::size_t argc) {
    const std::string pattern = want_text(ctx, args[0], "regex_valid");
    const int flags = flags_at(ctx, args, argc, 1, "regex_valid");
    if (pattern.size() > max_pattern_len) {
        return make_int(0);
    }
    compiled re;
    try {
        compile(ctx, re, pattern, flags, "regex_valid");
    } catch (const vm_error&) {
        return make_int(0);
    }
    return make_int(1);
}

value n_find(native_context& ctx, const value* args, std::size_t argc) {
    const std::string pattern = want_text(ctx, args[0], "regex_find");
    const std::string subject = want_text(ctx, args[1], "regex_find");
    const int flags = flags_at(ctx, args, argc, 2, "regex_find");
    check_subject(ctx, subject, "regex_find");
    compiled re;
    compile(ctx, re, pattern, flags, "regex_find");
    regmatch_t groups[group_limit] = {};
    if (!execute(re.regex, subject, 0, groups, group_limit)) {
        return null_value;
    }
    return match_map(ctx, subject, groups, group_limit);
}

value n_find_all(native_context& ctx, const value* args, std::size_t argc) {
    const std::string pattern = want_text(ctx, args[0], "regex_find_all");
    const std::string subject = want_text(ctx, args[1], "regex_find_all");
    const int flags = flags_at(ctx, args, argc, 2, "regex_find_all");
    check_subject(ctx, subject, "regex_find_all");
    compiled re;
    compile(ctx, re, pattern, flags, "regex_find_all");

    std::vector<value> found;
    std::size_t offset = 0;
    while (offset <= subject.size() && found.size() < match_limit) {
        regmatch_t groups[group_limit] = {};
        if (!execute(re.regex, subject, offset, groups, group_limit)) {
            break;
        }
        found.push_back(match_map(ctx, subject, groups, group_limit));
        const regoff_t end = groups[0].rm_eo;
        if (end <= static_cast<regoff_t>(offset)) {
            if (offset == subject.size()) {
                break;
            }
            ++offset;
        } else {
            offset = static_cast<std::size_t>(end);
        }
    }
    return list(ctx, found);
}

std::string expand(const std::string& replacement, const std::string& subject,
                   const regmatch_t* groups, std::size_t count) {
    std::string out;
    out.reserve(replacement.size());
    for (std::size_t i = 0; i < replacement.size(); ++i) {
        if (replacement[i] != '$' || i + 1 >= replacement.size()) {
            out.push_back(replacement[i]);
            continue;
        }
        const char next = replacement[i + 1];
        if (next == '$') {
            out.push_back('$');
            ++i;
            continue;
        }
        if (next >= '0' && next <= '9') {
            const std::size_t group = static_cast<std::size_t>(next - '0');
            if (group < count && groups[group].rm_so >= 0) {
                out.append(subject,
                           static_cast<std::size_t>(groups[group].rm_so),
                           static_cast<std::size_t>(groups[group].rm_eo -
                                                    groups[group].rm_so));
            }
            ++i;
            continue;
        }
        out.push_back('$');
    }
    return out;
}

value n_replace(native_context& ctx, const value* args, std::size_t argc) {
    const std::string pattern = want_text(ctx, args[0], "regex_replace");
    const std::string subject = want_text(ctx, args[1], "regex_replace");
    const std::string replacement = want_text(ctx, args[2], "regex_replace");
    const int flags = flags_at(ctx, args, argc, 3, "regex_replace");
    check_subject(ctx, subject, "regex_replace");
    compiled re;
    compile(ctx, re, pattern, flags, "regex_replace");

    std::string out;
    std::size_t offset = 0;
    std::size_t copied = 0;
    std::size_t replaced = 0;
    while (offset <= subject.size() && replaced < match_limit) {
        regmatch_t groups[group_limit] = {};
        if (!execute(re.regex, subject, offset, groups, group_limit)) {
            break;
        }
        const std::size_t start = static_cast<std::size_t>(groups[0].rm_so);
        const std::size_t end = static_cast<std::size_t>(groups[0].rm_eo);
        out.append(subject, copied, start - copied);
        out += expand(replacement, subject, groups, group_limit);
        copied = end;
        ++replaced;
        if (start == end && end == subject.size()) {
            break;
        }
        if (end <= offset) {
            if (offset == subject.size()) {
                break;
            }
            out.push_back(subject[offset]);
            copied = offset + 1;
            offset += 1;
        } else {
            offset = end;
        }
    }
    out.append(subject, copied, subject.size() - copied);
    return text(ctx, out);
}

value n_split(native_context& ctx, const value* args, std::size_t argc) {
    const std::string pattern = want_text(ctx, args[0], "regex_split");
    const std::string subject = want_text(ctx, args[1], "regex_split");
    const int flags = flags_at(ctx, args, argc, 2, "regex_split");
    check_subject(ctx, subject, "regex_split");
    compiled re;
    compile(ctx, re, pattern, flags, "regex_split");

    std::vector<std::string> parts;
    std::size_t offset = 0;
    std::size_t copied = 0;
    std::size_t splits = 0;
    while (offset <= subject.size() && splits < match_limit) {
        regmatch_t groups[group_limit] = {};
        if (!execute(re.regex, subject, offset, groups, group_limit)) {
            break;
        }
        const std::size_t start = static_cast<std::size_t>(groups[0].rm_so);
        const std::size_t end = static_cast<std::size_t>(groups[0].rm_eo);
        parts.push_back(subject.substr(copied, start - copied));
        ++splits;
        copied = end;
        if (start == end && end == subject.size()) {
            break;
        }
        if (end <= offset) {
            if (offset == subject.size()) {
                break;
            }
            copied = offset + 1;
            offset += 1;
        } else {
            offset = end;
        }
    }
    parts.push_back(subject.substr(copied));
    return list_of_text(ctx, parts);
}

value n_escape(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "regex_escape");
    std::string out;
    out.reserve(source.size() * 2);
    for (char c : source) {
        if (std::string(".^$*+?()[]{}|\\").find(c) != std::string::npos) {
            out.push_back('\\');
        }
        out.push_back(c);
    }
    return text(ctx, out);
}

} // namespace

const native_entry regex_native_table[] = {
    {"regex_match", 2, n_match, 2, 3},
    {"regex_find", 2, n_find, 2, 3},
    {"regex_find_all", 2, n_find_all, 2, 3},
    {"regex_replace", 3, n_replace, 3, 4},
    {"regex_split", 2, n_split, 2, 3},
    {"regex_escape", 1, n_escape},
    {"regex_valid", 1, n_valid, 1, 2},
};

const std::size_t regex_native_count =
    sizeof(regex_native_table) / sizeof(regex_native_table[0]);

} // namespace virex
