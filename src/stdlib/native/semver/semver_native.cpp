#include "stdlib/native/semver/semver_native.h"

#include "stdlib/native/native_util.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace virex {

namespace {

using native::list_of_text;
using native::text;
using native::want_int;
using native::want_list;
using native::want_text;

struct version {
    std::int64_t major = 0;
    std::int64_t minor = 0;
    std::int64_t patch = 0;
    std::vector<std::string> prerelease;
    std::vector<std::string> build;
};

bool numeric(const std::string& value) {
    if (value.empty()) {
        return false;
    }
    for (char c : value) {
        if (c < '0' || c > '9') {
            return false;
        }
    }
    return true;
}

bool identifier(const std::string& value, bool prerelease) {
    if (value.empty()) {
        return false;
    }
    for (char c : value) {
        const bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') ||
                        (c >= 'A' && c <= 'Z') || c == '-';
        if (!ok) {
            return false;
        }
    }
    if (prerelease && numeric(value) && value.size() > 1 && value[0] == '0') {
        return false;
    }
    return true;
}

bool number(const std::string& value, std::int64_t& out) {
    if (!numeric(value) || (value.size() > 1 && value[0] == '0')) {
        return false;
    }
    std::int64_t result = 0;
    for (char c : value) {
        const int digit = c - '0';
        if (result > (INT64_MAX - digit) / 10) {
            return false;
        }
        result = result * 10 + digit;
    }
    out = result;
    return true;
}

std::vector<std::string> split(const std::string& source, char separator) {
    std::vector<std::string> out;
    std::size_t start = 0;
    for (;;) {
        const std::size_t at = source.find(separator, start);
        if (at == std::string::npos) {
            out.push_back(source.substr(start));
            return out;
        }
        out.push_back(source.substr(start, at - start));
        start = at + 1;
    }
}

std::string join(const std::vector<std::string>& items, char separator) {
    std::string out;
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (i != 0) {
            out.push_back(separator);
        }
        out += items[i];
    }
    return out;
}

bool parse(const std::string& source, version& out) {
    std::string body = source;
    if (!body.empty() && (body[0] == 'v' || body[0] == 'V')) {
        body.erase(0, 1);
    }
    if (body.empty()) {
        return false;
    }

    std::string core = body;
    const std::size_t plus = core.find('+');
    if (plus != std::string::npos) {
        const std::string build = core.substr(plus + 1);
        core.erase(plus);
        if (build.empty()) {
            return false;
        }
        out.build = split(build, '.');
        for (const std::string& item : out.build) {
            if (!identifier(item, false)) {
                return false;
            }
        }
    }

    const std::size_t dash = core.find('-');
    if (dash != std::string::npos) {
        const std::string pre = core.substr(dash + 1);
        core.erase(dash);
        if (pre.empty()) {
            return false;
        }
        out.prerelease = split(pre, '.');
        for (const std::string& item : out.prerelease) {
            if (!identifier(item, true)) {
                return false;
            }
        }
    }

    const std::vector<std::string> parts = split(core, '.');
    if (parts.size() != 3) {
        return false;
    }
    if (!number(parts[0], out.major) || !number(parts[1], out.minor) ||
        !number(parts[2], out.patch)) {
        return false;
    }
    return true;
}

std::string format(const version& value) {
    std::string out = std::to_string(value.major) + "." +
                      std::to_string(value.minor) + "." +
                      std::to_string(value.patch);
    if (!value.prerelease.empty()) {
        out += "-" + join(value.prerelease, '.');
    }
    if (!value.build.empty()) {
        out += "+" + join(value.build, '.');
    }
    return out;
}

int compare_identifiers(const std::string& left, const std::string& right) {
    const bool left_number = numeric(left);
    const bool right_number = numeric(right);
    if (left_number && right_number) {
        if (left.size() != right.size()) {
            return left.size() < right.size() ? -1 : 1;
        }
        if (left < right) return -1;
        if (left > right) return 1;
        return 0;
    }
    if (left_number != right_number) {
        return left_number ? -1 : 1;
    }
    if (left < right) return -1;
    if (left > right) return 1;
    return 0;
}

int compare(const version& left, const version& right) {
    if (left.major != right.major) {
        return left.major < right.major ? -1 : 1;
    }
    if (left.minor != right.minor) {
        return left.minor < right.minor ? -1 : 1;
    }
    if (left.patch != right.patch) {
        return left.patch < right.patch ? -1 : 1;
    }
    if (left.prerelease.empty() && right.prerelease.empty()) {
        return 0;
    }
    if (left.prerelease.empty()) {
        return 1;
    }
    if (right.prerelease.empty()) {
        return -1;
    }
    const std::size_t count =
        std::min(left.prerelease.size(), right.prerelease.size());
    for (std::size_t i = 0; i < count; ++i) {
        const int order =
            compare_identifiers(left.prerelease[i], right.prerelease[i]);
        if (order != 0) {
            return order;
        }
    }
    if (left.prerelease.size() == right.prerelease.size()) {
        return 0;
    }
    return left.prerelease.size() < right.prerelease.size() ? -1 : 1;
}

std::vector<std::string> text_list(native_context& ctx, object_header* map,
                                   const char* key, const char* what) {
    value found = null_value;
    if (!ctx.h.map_get(map, text(ctx, key), found)) {
        return {};
    }
    object_header* items = want_list(ctx, found, what);
    std::vector<std::string> out;
    out.reserve(items->length);
    for (std::uint32_t i = 0; i < items->length; ++i) {
        out.push_back(want_text(ctx, list_data(items)[i], what));
    }
    return out;
}

version value_of(native_context& ctx, value v, const char* what) {
    object_header* object = ctx.h.object_of(v);
    if (object != nullptr && object->kind == obj_kind::string) {
        version out;
        if (!parse(want_text(ctx, v, what), out)) {
            throw vm_error(std::string(what) + ": invalid semantic version",
                           ctx.pc);
        }
        return out;
    }
    if (object == nullptr || object->kind != obj_kind::map) {
        throw vm_error(std::string(what) + " expects a version string or map",
                       ctx.pc);
    }
    version out;
    const char* keys[3] = {"major", "minor", "patch"};
    std::int64_t* fields[3] = {&out.major, &out.minor, &out.patch};
    for (int i = 0; i < 3; ++i) {
        value found = null_value;
        if (!ctx.h.map_get(object, text(ctx, keys[i]), found)) {
            throw vm_error(std::string(what) + ": missing " + keys[i], ctx.pc);
        }
        *fields[i] = want_int(ctx, found, what);
        if (*fields[i] < 0) {
            throw vm_error(std::string(what) + ": " + keys[i] +
                               " must not be negative",
                           ctx.pc);
        }
    }
    out.prerelease = text_list(ctx, object, "prerelease", what);
    out.build = text_list(ctx, object, "build", what);
    for (const std::string& item : out.prerelease) {
        if (!identifier(item, true)) {
            throw vm_error(std::string(what) + ": bad prerelease identifier",
                           ctx.pc);
        }
    }
    for (const std::string& item : out.build) {
        if (!identifier(item, false)) {
            throw vm_error(std::string(what) + ": bad build identifier", ctx.pc);
        }
    }
    return out;
}

value n_parse(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "semver_parse");
    version parsed;
    if (!parse(source, parsed)) {
        return null_value;
    }
    object_header* out = ctx.h.alloc_map();
    native::set_text(ctx, out, "major", make_int(parsed.major));
    native::set_text(ctx, out, "minor", make_int(parsed.minor));
    native::set_text(ctx, out, "patch", make_int(parsed.patch));
    native::set_text(ctx, out, "prerelease",
                     list_of_text(ctx, parsed.prerelease));
    native::set_text(ctx, out, "build", list_of_text(ctx, parsed.build));
    return make_obj(out);
}

value n_format(native_context& ctx, const value* args, std::size_t) {
    return text(ctx, format(value_of(ctx, args[0], "semver_format")));
}

value n_is_valid(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "semver_is_valid");
    version parsed;
    return make_int(parse(source, parsed) ? 1 : 0);
}

value n_compare(native_context& ctx, const value* args, std::size_t) {
    const version left = value_of(ctx, args[0], "semver_compare");
    const version right = value_of(ctx, args[1], "semver_compare");
    return make_int(compare(left, right));
}

value n_bump(native_context& ctx, const value* args, std::size_t) {
    version value = value_of(ctx, args[0], "semver_bump");
    const std::string part = want_text(ctx, args[1], "semver_bump");
    if (part == "major") {
        ++value.major;
        value.minor = 0;
        value.patch = 0;
    } else if (part == "minor") {
        ++value.minor;
        value.patch = 0;
    } else if (part == "patch") {
        ++value.patch;
    } else {
        throw vm_error("semver_bump expects major, minor or patch", ctx.pc);
    }
    value.prerelease.clear();
    value.build.clear();
    return text(ctx, format(value));
}

value n_sort(native_context& ctx, const value* args, std::size_t) {
    object_header* input = want_list(ctx, args[0], "semver_sort");
    std::vector<version> versions;
    versions.reserve(input->length);
    for (std::uint32_t i = 0; i < input->length; ++i) {
        versions.push_back(value_of(ctx, list_data(input)[i], "semver_sort"));
    }
    std::stable_sort(versions.begin(), versions.end(),
                     [](const version& left, const version& right) {
                         return compare(left, right) < 0;
                     });
    std::vector<std::string> out;
    out.reserve(versions.size());
    for (const version& item : versions) {
        out.push_back(format(item));
    }
    return list_of_text(ctx, out);
}

} // namespace

const native_entry semver_native_table[] = {
    {"semver_parse", 1, n_parse},
    {"semver_format", 1, n_format},
    {"semver_is_valid", 1, n_is_valid},
    {"semver_compare", 2, n_compare},
    {"semver_bump", 2, n_bump},
    {"semver_sort", 1, n_sort},
};

const std::size_t semver_native_count =
    sizeof(semver_native_table) / sizeof(semver_native_table[0]);

} // namespace virex
