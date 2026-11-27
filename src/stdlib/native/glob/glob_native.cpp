#include "stdlib/native/glob/glob_native.h"

#include "stdlib/native/native_util.h"

#include <glob.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace virex {

namespace {

using native::list_of_text;
using native::want_list;
using native::want_text;

bool class_match(const char* pattern, unsigned char ch, const char*& next) {
    // pattern points at '['. a missing close bracket makes the bracket an
    // ordinary character, which is what a filename like "a[1" expects.
    const char* body = pattern + 1;
    bool negate = false;
    if (*body == '!' || *body == '^') {
        negate = true;
        ++body;
    }
    const char* scan = body;
    if (*scan == ']') {
        ++scan;
    }
    const char* close = scan;
    while (*close != '\0' && *close != ']') {
        if (*close == '\\' && close[1] != '\0') {
            close += 2;
        } else {
            ++close;
        }
    }
    if (*close == '\0') {
        next = pattern + 1;
        return ch == '[';
    }

    bool matched = false;
    const char* it = body;
    while (it < close) {
        unsigned char low = 0;
        if (*it == '\\' && it + 1 < close) {
            low = static_cast<unsigned char>(it[1]);
            it += 2;
        } else {
            low = static_cast<unsigned char>(*it);
            ++it;
        }
        if (it < close && *it == '-' && it + 1 < close) {
            ++it;
            unsigned char high = 0;
            if (*it == '\\' && it + 1 < close) {
                high = static_cast<unsigned char>(it[1]);
                it += 2;
            } else {
                high = static_cast<unsigned char>(*it);
                ++it;
            }
            if (low <= ch && ch <= high) {
                matched = true;
            }
        } else if (ch == low) {
            matched = true;
        }
    }
    next = close + 1;
    return negate ? !matched : matched;
}

bool match_here(const std::string& pattern, const std::string& subject) {
    const char* p = pattern.c_str();
    const char* t = subject.c_str();
    const char* star = nullptr;
    const char* retry = nullptr;

    while (*t != '\0') {
        if (*p == '*') {
            star = p++;
            retry = t;
            continue;
        }
        if (*p == '?') {
            ++p;
            ++t;
            continue;
        }
        if (*p == '[') {
            const char* next = nullptr;
            if (class_match(p, static_cast<unsigned char>(*t), next)) {
                p = next;
                ++t;
                continue;
            }
        } else if (*p == '\\' && p[1] != '\0') {
            if (p[1] == *t) {
                p += 2;
                ++t;
                continue;
            }
        } else if (*p == *t) {
            ++p;
            ++t;
            continue;
        }
        if (star != nullptr) {
            p = star + 1;
            t = ++retry;
            continue;
        }
        return false;
    }
    while (*p == '*') {
        ++p;
    }
    return *p == '\0';
}

value n_match(native_context& ctx, const value* args, std::size_t) {
    const std::string pattern = want_text(ctx, args[0], "glob_match");
    const std::string subject = want_text(ctx, args[1], "glob_match");
    return make_int(match_here(pattern, subject) ? 1 : 0);
}

value n_filter(native_context& ctx, const value* args, std::size_t) {
    const std::string pattern = want_text(ctx, args[0], "glob_filter");
    object_header* items = want_list(ctx, args[1], "glob_filter");
    std::vector<std::string> out;
    out.reserve(items->length);
    for (std::uint32_t i = 0; i < items->length; ++i) {
        const std::string item = want_text(ctx, list_data(items)[i], "glob_filter");
        if (match_here(pattern, item)) {
            out.push_back(item);
        }
    }
    return list_of_text(ctx, out);
}

value n_files(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_fs_read) {
        throw vm_error("glob_files is disabled by sandbox policy", ctx.pc, "security");
    }
    const std::string pattern = want_text(ctx, args[0], "glob_files");
    glob_t found{};
    const int rc = ::glob(pattern.c_str(), 0, nullptr, &found);
    std::vector<std::string> out;
    if (rc == 0) {
        out.reserve(found.gl_pathc);
        for (std::size_t i = 0; i < found.gl_pathc; ++i) {
            out.push_back(found.gl_pathv[i]);
        }
    }
    ::globfree(&found);
    if (rc == GLOB_NOMATCH) {
        return list_of_text(ctx, out);
    }
    if (rc == GLOB_NOSPACE) {
        throw vm_error("glob_files: out of memory", ctx.pc);
    }
    if (rc == GLOB_ABORTED) {
        throw vm_error("glob_files: cannot read a directory", ctx.pc);
    }
    return list_of_text(ctx, out);
}

value n_escape(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "glob_escape");
    std::string out;
    out.reserve(source.size() * 2);
    for (char c : source) {
        if (c == '*' || c == '?' || c == '[' || c == ']' || c == '\\') {
            out.push_back('\\');
        }
        out.push_back(c);
    }
    return native::text(ctx, out);
}

value n_has_magic(native_context& ctx, const value* args, std::size_t) {
    const std::string pattern = want_text(ctx, args[0], "glob_has_magic");
    for (std::size_t i = 0; i < pattern.size(); ++i) {
        if (pattern[i] == '\\') {
            ++i;
            continue;
        }
        if (pattern[i] == '*' || pattern[i] == '?' || pattern[i] == '[') {
            return make_int(1);
        }
    }
    return make_int(0);
}

} // namespace

const native_entry glob_native_table[] = {
    {"glob_match", 2, n_match},
    {"glob_filter", 2, n_filter},
    {"glob_files", 1, n_files},
    {"glob_escape", 1, n_escape},
    {"glob_has_magic", 1, n_has_magic},
};

const std::size_t glob_native_count =
    sizeof(glob_native_table) / sizeof(glob_native_table[0]);

} // namespace virex
