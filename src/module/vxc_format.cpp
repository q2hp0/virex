#include "module/vxc_format.h"

#include "common/path_util.h"

#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <unordered_map>

namespace virex {

namespace {

const char magic[4] = {'v', 'x', 'c', '0'};
constexpr std::uint8_t current_version = 8;

// every count in the container is attacker controlled. a count is only ever
// trusted after it fits in the bytes that are left, so a hostile header
// cannot turn into a huge allocation before the file is proven too short.
constexpr std::uint32_t max_globals = 1u << 20;
constexpr std::uint32_t max_functions = 1u << 20;
constexpr std::uint32_t max_files = 1u << 20;
constexpr std::uint32_t max_lines = 1u << 22;
constexpr std::uint32_t max_members = 1u << 16;
constexpr std::uint32_t max_structs = 1u << 20;
constexpr std::uint32_t max_strings = 1u << 20;
constexpr std::uint32_t max_native_names = 1u << 20;

bool count_fits(std::uint32_t count, std::uint32_t cap,
                std::size_t remaining, std::size_t min_bytes) {
    if (count > cap) return false;
    if (min_bytes == 0) return true;
    return static_cast<std::size_t>(count) <= remaining / min_bytes;
}

void put_u16(std::vector<std::uint8_t>& buf, std::uint16_t v) {
    buf.push_back(static_cast<std::uint8_t>(v & 0xff));
    buf.push_back(static_cast<std::uint8_t>((v >> 8) & 0xff));
}

void put_u32(std::vector<std::uint8_t>& buf, std::uint32_t v) {
    buf.push_back(static_cast<std::uint8_t>(v & 0xff));
    buf.push_back(static_cast<std::uint8_t>((v >> 8) & 0xff));
    buf.push_back(static_cast<std::uint8_t>((v >> 16) & 0xff));
    buf.push_back(static_cast<std::uint8_t>((v >> 24) & 0xff));
}

void put_bytes(std::vector<std::uint8_t>& buf, const std::string& s) {
    put_u32(buf, static_cast<std::uint32_t>(s.size()));
    buf.insert(buf.end(), s.begin(), s.end());
}

struct reader {
    const std::uint8_t* data;
    std::size_t size;
    std::size_t at = 0;

    bool need(std::size_t n) const {
        return n <= size && at <= size - n;
    }

    std::size_t remaining() const {
        return at <= size ? size - at : 0;
    }

    bool u8(std::uint8_t& out) {
        if (!need(1)) return false;
        out = data[at++];
        return true;
    }

    bool u16(std::uint16_t& out) {
        if (!need(2)) return false;
        out = static_cast<std::uint16_t>(data[at]) |
              static_cast<std::uint16_t>(data[at + 1]) << 8;
        at += 2;
        return true;
    }

    bool u32(std::uint32_t& out) {
        if (!need(4)) return false;
        out = static_cast<std::uint32_t>(data[at]) |
              (static_cast<std::uint32_t>(data[at + 1]) << 8) |
              (static_cast<std::uint32_t>(data[at + 2]) << 16) |
              (static_cast<std::uint32_t>(data[at + 3]) << 24);
        at += 4;
        return true;
    }

    bool str(std::string& out) {
        std::uint32_t len = 0;
        if (!u32(len) || !need(len)) return false;
        out.assign(reinterpret_cast<const char*>(data + at), len);
        at += len;
        return true;
    }
};

} // namespace

std::vector<std::uint8_t> encode_vxc(const vxc_module& mod) {
    std::vector<std::uint8_t> buf;
    buf.insert(buf.end(), magic, magic + 4);
    buf.push_back(current_version);

    put_u32(buf, static_cast<std::uint32_t>(mod.code.size()));
    buf.insert(buf.end(), mod.code.begin(), mod.code.end());

    put_u32(buf, mod.global_count);
    put_u32(buf, static_cast<std::uint32_t>(mod.functions.size()));
    for (const auto& f : mod.functions) {
        put_bytes(buf, f.name);
        put_u16(buf, f.arity);
        put_u16(buf, f.min_arity);
        put_u16(buf, f.locals);
        put_u16(buf, f.slots);
        put_u32(buf, f.entry);
        put_u32(buf, f.end);
        put_u32(buf, f.max_stack);
    }

    put_u32(buf, static_cast<std::uint32_t>(mod.files.size()));
    for (const auto& f : mod.files) {
        put_bytes(buf, f);
    }

    put_u32(buf, static_cast<std::uint32_t>(mod.lines.size()));
    for (const auto& e : mod.lines) {
        put_u32(buf, e.offset);
        put_u32(buf, e.line);
        put_u32(buf, e.file);
    }

    put_u32(buf, static_cast<std::uint32_t>(mod.members.size()));
    for (const auto& s : mod.members) {
        put_bytes(buf, s);
    }

    put_u32(buf, static_cast<std::uint32_t>(mod.structs.size()));
    for (const auto& s : mod.structs) {
        put_bytes(buf, s.name);
        put_u32(buf, static_cast<std::uint32_t>(s.fields.size()));
        for (const auto& field : s.fields) {
            put_bytes(buf, field);
        }
        // one descriptor per field, in the same order. an empty string keeps
        // the field unconstrained, which is what an unannotated source
        // declaration produces.
        put_u32(buf, static_cast<std::uint32_t>(s.fields.size()));
        for (std::size_t i = 0; i < s.fields.size(); ++i) {
            put_bytes(buf, i < s.field_types.size() ? s.field_types[i]
                                                    : std::string());
        }
        std::uint32_t methods = 0;
        for (std::uint16_t fn : s.method_index) {
            if (fn != std::numeric_limits<std::uint16_t>::max()) {
                ++methods;
            }
        }
        put_u32(buf, methods);
        for (std::uint32_t i = 0; i < s.method_index.size(); ++i) {
            std::uint16_t fn = s.method_index[i];
            if (fn == std::numeric_limits<std::uint16_t>::max()) {
                continue;
            }
            put_u16(buf, static_cast<std::uint16_t>(i));
            put_u16(buf, fn);
        }
    }

    put_u32(buf, static_cast<std::uint32_t>(mod.strings.size()));
    for (const auto& s : mod.strings) {
        put_bytes(buf, s);
    }

    put_u32(buf, static_cast<std::uint32_t>(mod.native_names.size()));
    for (const auto& s : mod.native_names) {
        put_bytes(buf, s);
    }

    put_bytes(buf, file_basename(mod.name));
    return buf;
}

bool decode_vxc(const std::uint8_t* data, std::size_t size, vxc_module& out) {
    if (data == nullptr || size < 9) return false;
    if (std::memcmp(data, magic, 4) != 0) return false;

    reader r{data, size, 4};
    std::uint8_t version = 0;
    // Check the version before reading its layout; guessing the fields is how old containers get misread.
    // check the version before reading fields. guessing an old layout is not compatibility.
    // reject what we do not understand and keep the damage contained.
    if (!r.u8(version) || version == 0 || version > current_version) return false;

    out = vxc_module{};
    out.version = version;

    std::uint32_t code_len = 0;
    if (!r.u32(code_len) || !r.need(code_len)) return false;
    if (code_len > (32u * 1024u * 1024u)) return false;
    out.code.assign(data + r.at, data + r.at + code_len);
    r.at += code_len;

    out.functions.clear();
    out.lines.clear();
    out.global_count = 0;
    if (version >= 2) {
        std::uint32_t func_count = 0;
        if (!r.u32(out.global_count) || !r.u32(func_count)) return false;
        // version 8 inserted min_arity between arity and locals, so the
        // size check has to use the layout the file actually declares
        const std::size_t function_bytes = version >= 8 ? 24 : 22;
        if (!count_fits(out.global_count, max_globals, r.remaining(), 0) ||
            !count_fits(func_count, max_functions, r.remaining(),
                        function_bytes)) {
            return false;
        }
        out.functions.reserve(func_count);
        for (std::uint32_t i = 0; i < func_count; ++i) {
            vxc_function f;
            if (!r.str(f.name) || !r.u16(f.arity)) {
                return false;
            }
            if (version >= 8) {
                if (!r.u16(f.min_arity) || f.min_arity > f.arity) {
                    return false;
                }
            } else {
                f.min_arity = f.arity;
            }
            if (!r.u16(f.locals) || !r.u16(f.slots) || !r.u32(f.entry) ||
                !r.u32(f.end) || !r.u32(f.max_stack)) {
                return false;
            }
            out.functions.push_back(std::move(f));
        }
    }

    if (version >= 5) {
        std::uint32_t file_count = 0;
        if (!r.u32(file_count)) return false;
        if (!count_fits(file_count, max_files, r.remaining(), 4)) {
            return false;
        }
        out.files.reserve(file_count);
        for (std::uint32_t i = 0; i < file_count; ++i) {
            std::string s;
            if (!r.str(s)) return false;
            out.files.push_back(std::move(s));
        }
    }

    if (version >= 3) {
        std::uint32_t line_count = 0;
        if (!r.u32(line_count)) return false;
        if (!count_fits(line_count, max_lines, r.remaining(),
                        version >= 5 ? 12 : 8)) {
            return false;
        }
        out.lines.reserve(line_count);
        for (std::uint32_t i = 0; i < line_count; ++i) {
            line_info e;
            if (!r.u32(e.offset) || !r.u32(e.line)) return false;
            if (version >= 5 && !r.u32(e.file)) return false;
            if (e.file != 0 && e.file >= out.files.size()) return false;
            out.lines.push_back(e);
        }
    }

    if (version >= 4) {
        std::uint32_t member_count = 0;
        if (!r.u32(member_count) ||
            member_count > std::numeric_limits<std::uint16_t>::max()) {
            return false;
        }
        if (!count_fits(member_count, max_members, r.remaining(), 4)) {
            return false;
        }
        out.members.reserve(member_count);
        std::unordered_map<std::string, std::uint16_t> ids;
        for (std::uint32_t i = 0; i < member_count; ++i) {
            std::string s;
            if (!r.str(s)) return false;
            ids[s] = static_cast<std::uint16_t>(i);
            out.members.push_back(std::move(s));
        }

        std::uint32_t struct_count = 0;
        if (!r.u32(struct_count)) return false;
        if (!count_fits(struct_count, max_structs, r.remaining(), 8)) {
            return false;
        }
        // each struct allocates two member_count-sized index vectors, so cap the
        // product before a hostile file turns metadata into a giant allocation.
        const std::uint64_t index_bytes =
            static_cast<std::uint64_t>(member_count) * sizeof(std::uint16_t) * 2ULL;
        if (index_bytes > 0 &&
            static_cast<std::uint64_t>(struct_count) >
                (64ULL * 1024ULL * 1024ULL) / index_bytes) {
            return false;
        }
        out.structs.reserve(struct_count);
        for (std::uint32_t i = 0; i < struct_count; ++i) {
            struct_info s;
            if (!r.str(s.name)) return false;
            std::uint32_t field_count = 0;
            if (!r.u32(field_count) ||
                field_count > std::numeric_limits<std::uint16_t>::max()) {
                return false;
            }
            if (!count_fits(field_count, max_members, r.remaining(), 4)) {
                return false;
            }
            s.fields.reserve(field_count);
            for (std::uint32_t f = 0; f < field_count; ++f) {
                std::string field;
                if (!r.str(field)) return false;
                s.fields.push_back(std::move(field));
            }
            s.field_types.assign(field_count, std::string());
            if (version >= 6) {
                std::uint32_t type_count = 0;
                if (!r.u32(type_count) || type_count != field_count) {
                    return false;
                }
                for (std::uint32_t f = 0; f < type_count; ++f) {
                    if (!r.str(s.field_types[f])) return false;
                }
            }
            s.field_index.assign(member_count,
                                 std::numeric_limits<std::uint16_t>::max());
            for (std::uint32_t f = 0; f < s.fields.size(); ++f) {
                auto at = ids.find(s.fields[f]);
                if (at == ids.end()) return false;
                s.field_index[at->second] = static_cast<std::uint16_t>(f);
            }
            s.method_index.assign(member_count,
                                  std::numeric_limits<std::uint16_t>::max());
            std::uint32_t method_count = 0;
            if (!r.u32(method_count)) return false;
            if (!count_fits(method_count, member_count, r.remaining(), 4)) {
                return false;
            }
            for (std::uint32_t m = 0; m < method_count; ++m) {
                std::uint16_t member = 0;
                std::uint16_t fn = 0;
                if (!r.u16(member) || !r.u16(fn)) return false;
                if (member >= member_count || fn >= out.functions.size()) {
                    return false;
                }
                if (s.method_index[member] !=
                    std::numeric_limits<std::uint16_t>::max()) {
                    return false;
                }
                s.method_index[member] = fn;
            }
            out.structs.push_back(std::move(s));
        }
    }

    std::uint32_t str_count = 0;
    if (!r.u32(str_count)) return false;
    if (!count_fits(str_count, max_strings, r.remaining(), 4)) {
        return false;
    }
    out.strings.clear();
    out.strings.reserve(str_count);
    for (std::uint32_t i = 0; i < str_count; ++i) {
        std::string s;
        if (!r.str(s)) return false;
        out.strings.push_back(std::move(s));
    }

    if (version >= 7) {
        std::uint32_t native_count = 0;
        if (!r.u32(native_count)) return false;
        if (!count_fits(native_count, max_native_names, r.remaining(), 4)) {
            return false;
        }
        out.native_names.clear();
        out.native_names.reserve(native_count);
        for (std::uint32_t i = 0; i < native_count; ++i) {
            std::string s;
            if (!r.str(s)) return false;
            out.native_names.push_back(std::move(s));
        }
    }

    if (!r.str(out.name)) return false;
    return true;
}

bool write_vxc(const std::string& path, const vxc_module& mod) {
    std::vector<std::uint8_t> buf = encode_vxc(mod);
    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    out.write(reinterpret_cast<const char*>(buf.data()),
              static_cast<std::streamsize>(buf.size()));
    return out.good();
}

bool read_vxc(const std::string& path, vxc_module& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;

    in.seekg(0, std::ios::end);
    const std::streamoff size = in.tellg();
    if (size < 0) return false;
    constexpr std::streamoff max_vxc = 64 * 1024 * 1024;
    if (size > max_vxc) return false;
    in.seekg(0, std::ios::beg);

    std::vector<std::uint8_t> buf(static_cast<std::size_t>(size));
    if (!buf.empty() &&
        !in.read(reinterpret_cast<char*>(buf.data()),
                 static_cast<std::streamsize>(buf.size()))) {
        return false;
    }
    return decode_vxc(buf.data(), buf.size(), out);
}

}
