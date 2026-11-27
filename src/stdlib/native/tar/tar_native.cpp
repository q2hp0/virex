#include "stdlib/native/tar/tar_native.h"

#include "stdlib/native/fs/fs_ops.h"
#include "stdlib/native/native_util.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace virex {

namespace {

using native::list;
using native::list_of_text;
using native::set_text;
using native::text;
using native::want_list;
using native::want_map;
using native::want_text;

constexpr std::size_t tar_block = 512;
constexpr std::uint64_t tar_max_size = 077777777777ULL;
constexpr std::uint64_t tar_max_mtime = 077777777777ULL;
constexpr std::uint64_t tar_max_mode = 07777;

[[noreturn]] void fail(native_context& ctx, const char* what,
                       const std::string& detail) {
    throw vm_error(std::string(what) + ": " + detail, ctx.pc, "format");
}

[[noreturn]] void fail_code(native_context& ctx, const char* what,
                            const std::error_code& ec) {
    throw vm_error(std::string(what) + ": " + ec.message(), ctx.pc, "os",
                   "runtime", ec ? ec.value() : 0);
}

bool all_zero(const char* data, std::size_t len) {
    for (std::size_t i = 0; i < len; ++i) {
        if (data[i] != '\0') {
            return false;
        }
    }
    return true;
}

std::string field_text(const char* field, std::size_t len) {
    std::size_t n = 0;
    while (n < len && field[n] != '\0') {
        ++n;
    }
    return std::string(field, n);
}

// ustar stores numbers as zero padded octal, but gnu tar falls back to a
// big endian base 256 field when a value does not fit. both are read here.
std::uint64_t read_number(native_context& ctx, const char* field,
                          std::size_t len, const char* what) {
    const unsigned char first = static_cast<unsigned char>(field[0]);
    if ((first & 0x80U) != 0) {
        if (first == 0xffU) {
            fail(ctx, what, "negative numeric field");
        }
        std::uint64_t value = first & 0x7fU;
        for (std::size_t i = 1; i < len; ++i) {
            if (value >
                (std::numeric_limits<std::uint64_t>::max() >> 8)) {
                fail(ctx, what, "numeric field is too large");
            }
            value = (value << 8) |
                    static_cast<unsigned char>(field[i]);
        }
        return value;
    }

    std::size_t i = 0;
    while (i < len && field[i] == ' ') {
        ++i;
    }
    std::uint64_t value = 0;
    bool digits = false;
    while (i < len && field[i] >= '0' && field[i] <= '7') {
        if (value > (std::numeric_limits<std::uint64_t>::max() >> 3)) {
            fail(ctx, what, "numeric field is too large");
        }
        value = (value << 3) | static_cast<unsigned>(field[i] - '0');
        digits = true;
        ++i;
    }
    while (i < len && (field[i] == '\0' || field[i] == ' ')) {
        ++i;
    }
    if (i != len) {
        fail(ctx, what, "invalid numeric field");
    }
    return digits ? value : 0;
}

std::uint64_t unsigned_checksum(const char* header) {
    std::uint64_t sum = 0;
    for (std::size_t i = 0; i < tar_block; ++i) {
        sum += (i >= 148 && i < 156)
                   ? static_cast<std::uint64_t>(' ')
                   : static_cast<unsigned char>(header[i]);
    }
    return sum;
}

std::int64_t signed_checksum(const char* header) {
    std::int64_t sum = 0;
    for (std::size_t i = 0; i < tar_block; ++i) {
        sum += (i >= 148 && i < 156)
                   ? static_cast<std::int64_t>(' ')
                   : static_cast<std::int64_t>(
                         static_cast<signed char>(header[i]));
    }
    return sum;
}

bool is_file_type(char type) {
    return type == '\0' || type == '0' || type == ' ' || type == '7';
}

const char* type_name(char type) {
    switch (type) {
    case '\0':
    case '0':
    case ' ':
    case '7':
        return "file";
    case '1':
        return "link";
    case '2':
        return "symlink";
    case '3':
        return "chr";
    case '4':
        return "blk";
    case '5':
        return "dir";
    case '6':
        return "fifo";
    default:
        return "other";
    }
}

struct tar_entry {
    std::string name;
    std::string link;
    std::uint64_t size = 0;
    std::uint32_t mode = 0;
    std::int64_t mtime = 0;
    char type = '0';
    std::size_t data_offset = 0;
};

// entries keep an offset into the archive instead of a copy of their bytes, so
// listing a large archive does not duplicate every file.
std::vector<tar_entry> parse_archive(native_context& ctx,
                                     const std::string& source,
                                     const char* what) {
    std::vector<tar_entry> entries;
    std::size_t pos = 0;
    while (pos < source.size()) {
        if (source.size() - pos < tar_block) {
            fail(ctx, what, "truncated header");
        }
        const char* header = source.data() + pos;
        if (all_zero(header, tar_block)) {
            for (std::size_t i = pos; i < source.size(); ++i) {
                if (source[i] != '\0') {
                    fail(ctx, what,
                         "trailing data after the end of the archive");
                }
            }
            break;
        }

        const std::uint64_t stored =
            read_number(ctx, header + 148, 8, what);
        const std::uint64_t plain = unsigned_checksum(header);
        const std::int64_t signed_sum = signed_checksum(header);
        if (stored != plain &&
            (signed_sum < 0 ||
             stored != static_cast<std::uint64_t>(signed_sum))) {
            fail(ctx, what, "header checksum does not match");
        }

        const bool ustar = std::memcmp(header + 257, "ustar", 5) == 0;
        if (!ustar && !all_zero(header + 257, 6)) {
            fail(ctx, what, "unsupported header magic");
        }

        const char type = header[156];
        if (type == 'x' || type == 'g' || type == 'X' || type == 'L' ||
            type == 'K' || type == 'S' || type == 'D' || type == 'M' ||
            type == 'V' || type == 'N') {
            fail(ctx, what,
                 std::string("extended header type is not supported: ") +
                     type_name(type) + " (" + type + ")");
        }

        tar_entry entry;
        entry.type = type;
        entry.name = field_text(header, 100);
        if (ustar) {
            const std::string prefix = field_text(header + 345, 155);
            if (!prefix.empty()) {
                entry.name = prefix + "/" + entry.name;
            }
        }
        if (entry.name.empty()) {
            fail(ctx, what, "entry has an empty name");
        }
        entry.link = field_text(header + 157, 100);
        entry.mode = static_cast<std::uint32_t>(
            read_number(ctx, header + 100, 8, what) & tar_max_mode);
        const std::uint64_t size =
            read_number(ctx, header + 124, 12, what);
        const std::uint64_t mtime =
            read_number(ctx, header + 136, 12, what);
        if (size > tar_max_size || mtime > tar_max_mtime) {
            fail(ctx, what, "entry size or time is out of range");
        }
        entry.size = size;
        entry.mtime = static_cast<std::int64_t>(mtime);

        if (size > source.size() - pos - tar_block) {
            fail(ctx, what, "entry data is truncated");
        }
        entry.data_offset = pos + tar_block;
        const std::uint64_t padded = (size + tar_block - 1) / tar_block *
                                     tar_block;
        pos += tar_block + static_cast<std::size_t>(padded);
        entries.push_back(std::move(entry));
    }
    return entries;
}

value entry_map(native_context& ctx, const tar_entry& entry) {
    object_header* out = ctx.h.alloc_map();
    set_text(ctx, out, "name", text(ctx, entry.name));
    set_text(ctx, out, "size",
             make_int(static_cast<std::int64_t>(entry.size)));
    set_text(ctx, out, "mode",
             make_int(static_cast<std::int64_t>(entry.mode)));
    set_text(ctx, out, "mtime", make_int(entry.mtime));
    set_text(ctx, out, "type", text(ctx, type_name(entry.type)));
    set_text(ctx, out, "link", text(ctx, entry.link));
    return make_obj(out);
}

value n_list(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_fs_read) {
        throw vm_error("tar_list is disabled by sandbox policy", ctx.pc, "security");
    }
    const std::string source = want_text(ctx, args[0], "tar_list");
    const std::vector<tar_entry> entries =
        parse_archive(ctx, source, "tar_list");
    std::vector<value> out;
    out.reserve(entries.size());
    for (const tar_entry& entry : entries) {
        out.push_back(entry_map(ctx, entry));
    }
    return list(ctx, out);
}

value n_read(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_fs_read) {
        throw vm_error("tar_read is disabled by sandbox policy", ctx.pc, "security");
    }
    const std::string source = want_text(ctx, args[0], "tar_read");
    const std::string wanted = want_text(ctx, args[1], "tar_read");
    const std::vector<tar_entry> entries =
        parse_archive(ctx, source, "tar_read");
    const tar_entry* found = nullptr;
    for (const tar_entry& entry : entries) {
        if (entry.name == wanted) {
            found = &entry;
        }
    }
    if (found == nullptr) {
        fail(ctx, "tar_read", "no entry named " + wanted);
    }
    if (!is_file_type(found->type)) {
        fail(ctx, "tar_read",
             "entry is not a file: " + wanted);
    }
    return text(ctx, source.substr(found->data_offset,
                                   static_cast<std::size_t>(found->size)));
}

// relative names are the only names extraction accepts. empty and dot
// components disappear, parent hops are refused, and a leading slash marks an
// absolute path rather than a name inside the destination.
bool normalize_relative(const std::string& raw, std::string& out) {
    out.clear();
    if (raw.empty() || raw[0] == '/') {
        return false;
    }
    if (raw.find('\0') != std::string::npos) {
        return false;
    }
    std::size_t start = 0;
    while (start <= raw.size()) {
        const std::size_t slash = raw.find('/', start);
        const std::string part =
            raw.substr(start, slash == std::string::npos
                                   ? std::string::npos
                                   : slash - start);
        if (!part.empty() && part != ".") {
            if (part == "..") {
                return false;
            }
            if (!out.empty()) {
                out += '/';
            }
            out += part;
        }
        if (slash == std::string::npos) {
            break;
        }
        start = slash + 1;
    }
    return true;
}

struct fd_holder {
    int fd = -1;
    fd_holder() = default;
    explicit fd_holder(int f) : fd(f) {}
    fd_holder(const fd_holder&) = delete;
    fd_holder& operator=(const fd_holder&) = delete;
    ~fd_holder() {
        if (fd >= 0) ::close(fd);
    }
    int get() const { return fd; }
    int release() {
        const int f = fd;
        fd = -1;
        return f;
    }
    void reset(int f) {
        if (fd >= 0) ::close(fd);
        fd = f;
    }
};

bool split_path(const std::string& path, std::vector<std::string>& out) {
    out.clear();
    std::size_t start = 0;
    while (start <= path.size()) {
        const std::size_t slash = path.find('/', start);
        std::string part =
            path.substr(start, slash == std::string::npos
                                   ? std::string::npos
                                   : slash - start);
        if (!part.empty()) {
            out.push_back(std::move(part));
        }
        if (slash == std::string::npos) {
            break;
        }
        start = slash + 1;
    }
    return !out.empty();
}

// open `name` under `dir` as a real directory. O_NOFOLLOW turns a symlink
// planted at any component into an error instead of a path out of the tree.
int open_dir_component(int dir, const std::string& name) {
    return ::openat(dir, name.c_str(),
                    O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
}

// walk `path` from `root`, creating missing directories when asked. every
// component is opened with O_NOFOLLOW, so a pre-existing symlink cannot
// redirect the walk. the returned fd refers to the directory named by path.
bool open_path_dir(int root, const std::string& path, bool create, int& out,
                   std::error_code& ec) {
    std::vector<std::string> parts;
    if (!split_path(path, parts)) {
        ec = std::error_code(EINVAL, std::generic_category());
        return false;
    }
    fd_holder current(::openat(root, ".", O_RDONLY | O_DIRECTORY | O_CLOEXEC));
    if (current.get() < 0) {
        ec = std::error_code(errno, std::generic_category());
        return false;
    }
    for (const std::string& part : parts) {
        int next = open_dir_component(current.get(), part);
        if (next < 0 && create && errno == ENOENT) {
            if (::mkdirat(current.get(), part.c_str(), 0755) != 0 &&
                errno != EEXIST) {
                ec = std::error_code(errno, std::generic_category());
                return false;
            }
            next = open_dir_component(current.get(), part);
        }
        if (next < 0) {
            ec = std::error_code(errno, std::generic_category());
            return false;
        }
        current.reset(next);
    }
    out = current.release();
    return true;
}

// open the directory that holds the final component of `path`, creating the
// chain if needed. the final component is intentionally left untouched.
bool open_parent_dir(int root, const std::string& path, int& out,
                     std::string& leaf, std::error_code& ec) {
    std::vector<std::string> parts;
    if (!split_path(path, parts) || parts.size() < 1) {
        ec = std::error_code(EINVAL, std::generic_category());
        return false;
    }
    leaf = parts.back();
    if (parts.size() == 1) {
        out = ::openat(root, ".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        if (out < 0) {
            ec = std::error_code(errno, std::generic_category());
            return false;
        }
        return true;
    }
    std::string parent;
    for (std::size_t i = 0; i + 1 < parts.size(); ++i) {
        if (!parent.empty()) {
            parent += '/';
        }
        parent += parts[i];
    }
    return open_path_dir(root, parent, true, out, ec);
}

void apply_fd_times(native_context& ctx, const char* what, int fd,
                    std::int64_t mtime) {
    const timespec times[2] = {
        {static_cast<time_t>(mtime), 0},
        {static_cast<time_t>(mtime), 0},
    };
    if (::futimens(fd, times) != 0) {
        fail_code(ctx, what, std::error_code(errno, std::generic_category()));
    }
}

void apply_fd_mode(native_context& ctx, const char* what, int fd,
                   std::uint32_t mode) {
    if (::fchmod(fd, static_cast<mode_t>(mode & 0777)) != 0) {
        fail_code(ctx, what, std::error_code(errno, std::generic_category()));
    }
}

struct extract_target {
    const tar_entry* entry = nullptr;
    std::string path;
};

value n_extract(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_fs_read) {
        throw vm_error("tar_extract is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    if (!ctx.allow_fs_write) {
        throw vm_error("tar_extract is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    const std::string source = want_text(ctx, args[0], "tar_extract");
    const std::string destination = want_text(ctx, args[1], "tar_extract");
    if (destination.empty()) {
        fail(ctx, "tar_extract", "destination is empty");
    }
    const std::vector<tar_entry> entries =
        parse_archive(ctx, source, "tar_extract");

    // every name and type is checked before the first write, so a bad entry
    // leaves the destination untouched.
    std::vector<extract_target> plan;
    for (const tar_entry& entry : entries) {
        std::string path;
        if (!normalize_relative(entry.name, path)) {
            fail(ctx, "tar_extract", "unsafe entry name: " + entry.name);
        }
        if (entry.type == '5') {
            if (path.empty()) {
                continue;
            }
        } else if (is_file_type(entry.type)) {
            if (path.empty()) {
                fail(ctx, "tar_extract", "unsafe entry name: " + entry.name);
            }
        } else {
            fail(ctx, "tar_extract",
                 std::string("unsupported entry type ") +
                     type_name(entry.type) + " for " + entry.name);
        }
        plan.push_back(extract_target{&entry, std::move(path)});
    }

    std::error_code ec;
    if (!fsx::make_dirs(destination, ec)) {
        fail_code(ctx, "tar_extract", ec);
    }
    fd_holder root(::open(destination.c_str(),
                          O_RDONLY | O_DIRECTORY | O_CLOEXEC));
    if (root.get() < 0) {
        fail_code(ctx, "tar_extract",
                  std::error_code(errno, std::generic_category()));
    }

    std::vector<std::string> extracted;
    std::vector<const extract_target*> dirs;
    for (const extract_target& target : plan) {
        if (target.entry->type == '5') {
            int dir_fd = -1;
            if (!open_path_dir(root.get(), target.path, true, dir_fd, ec)) {
                fail_code(ctx, "tar_extract", ec);
            }
            ::close(dir_fd);
            dirs.push_back(&target);
            extracted.push_back(target.path);
            continue;
        }

        int parent_fd = -1;
        std::string leaf;
        if (!open_parent_dir(root.get(), target.path, parent_fd, leaf, ec)) {
            fail_code(ctx, "tar_extract", ec);
        }
        fd_holder parent(parent_fd);
        const std::uint64_t offset = target.entry->data_offset;
        const std::uint64_t size = target.entry->size;
        if (offset > source.size() || size > source.size() - offset) {
            fail(ctx, "tar_extract", "entry data is out of range");
        }
        // O_NOFOLLOW refuses to follow a symlink in the final position, so the
        // write lands in a fresh regular file inside the destination.
        fd_holder file(::openat(parent.get(), leaf.c_str(),
                                O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC |
                                    O_NOFOLLOW,
                                0644));
        if (file.get() < 0) {
            if (errno == ELOOP) {
                fail(ctx, "tar_extract",
                     "refusing to write through a link: " + target.path);
            }
            fail_code(ctx, "tar_extract",
                      std::error_code(errno, std::generic_category()));
        }
        const char* data = source.data() + offset;
        std::size_t left = static_cast<std::size_t>(size);
        while (left > 0) {
            const ssize_t wrote = ::write(file.get(), data, left);
            if (wrote < 0) {
                if (errno == EINTR) {
                    continue;
                }
                fail_code(ctx, "tar_extract",
                          std::error_code(errno, std::generic_category()));
            }
            if (wrote == 0) {
                fail(ctx, "tar_extract", "short write: " + target.path);
            }
            data += wrote;
            left -= static_cast<std::size_t>(wrote);
        }
        apply_fd_mode(ctx, "tar_extract", file.get(),
                      target.entry->mode == 0 ? 0644 : target.entry->mode);
        apply_fd_times(ctx, "tar_extract", file.get(), target.entry->mtime);
        extracted.push_back(target.path);
    }

    // directory permissions are applied last, deepest first, so a directory
    // with restrictive permissions cannot stop its own children from landing.
    // each path is reopened component by component with O_NOFOLLOW, so the
    // final chmod can never be redirected by a planted symlink.
    for (auto it = dirs.rbegin(); it != dirs.rend(); ++it) {
        int dir_fd = -1;
        if (!open_path_dir(root.get(), (*it)->path, false, dir_fd, ec)) {
            fail_code(ctx, "tar_extract", ec);
        }
        fd_holder dir(dir_fd);
        apply_fd_mode(ctx, "tar_extract", dir.get(),
                      (*it)->entry->mode == 0 ? 0755 : (*it)->entry->mode);
        apply_fd_times(ctx, "tar_extract", dir.get(), (*it)->entry->mtime);
    }
    return list_of_text(ctx, extracted);
}

void map_text(native_context& ctx, object_header* map, const char* key,
              std::string& out, bool& present) {
    value v = null_value;
    present = false;
    if (!ctx.h.map_get(map, text(ctx, key), v) || v == null_value) {
        return;
    }
    object_header* o = ctx.h.object_of(v);
    if (o == nullptr || o->kind != obj_kind::string) {
        fail(ctx, "tar_create",
             std::string("field ") + key + " must be text");
    }
    out.assign(string_data(o), o->length);
    present = true;
}

void map_number(native_context& ctx, object_header* map, const char* key,
                std::int64_t& out, bool& present) {
    value v = null_value;
    present = false;
    if (!ctx.h.map_get(map, text(ctx, key), v) || v == null_value) {
        return;
    }
    if (!is_int(v)) {
        fail(ctx, "tar_create",
             std::string("field ") + key + " must be an int");
    }
    out = int_of(v);
    present = true;
}

struct build_entry {
    std::string name;
    std::string link;
    std::string data;
    std::uint64_t size = 0;
    std::uint64_t mode = 0;
    std::uint64_t mtime = 0;
    char type = '0';
};

// a name longer than a hundred bytes is split at a slash into the prefix and
// name fields that ustar stores separately.
bool split_name(const std::string& name, std::string& prefix,
                std::string& rest) {
    if (name.size() <= 100) {
        prefix.clear();
        rest = name;
        return true;
    }
    if (name.size() > 256) {
        return false;
    }
    std::size_t split = std::string::npos;
    for (std::size_t i = 1; i < name.size(); ++i) {
        if (name[i] != '/') {
            continue;
        }
        if (i <= 155 && name.size() - i - 1 > 0 &&
            name.size() - i - 1 <= 100) {
            split = i;
        }
    }
    if (split == std::string::npos) {
        return false;
    }
    prefix = name.substr(0, split);
    rest = name.substr(split + 1);
    return true;
}

bool put_octal(char* field, std::size_t len, std::uint64_t value) {
    const std::size_t digits = len - 1;
    if (digits < 21 && value >= (1ULL << (3 * digits))) {
        return false;
    }
    for (std::size_t i = 0; i < digits; ++i) {
        field[digits - 1 - i] = static_cast<char>('0' + (value & 7));
        value >>= 3;
    }
    field[digits] = '\0';
    return true;
}

std::string make_header(native_context& ctx, const build_entry& entry) {
    std::string prefix;
    std::string rest;
    if (!split_name(entry.name, prefix, rest)) {
        fail(ctx, "tar_create",
             "entry name is too long for a ustar header: " + entry.name);
    }
    if (entry.link.size() > 100 ||
        entry.link.find('\0') != std::string::npos) {
        fail(ctx, "tar_create",
             "link target must fit in a hundred bytes: " + entry.name);
    }

    std::string header(tar_block, '\0');
    char* h = header.data();
    std::memcpy(h, rest.data(), rest.size());
    if (!prefix.empty()) {
        std::memcpy(h + 345, prefix.data(), prefix.size());
    }
    put_octal(h + 100, 8, entry.mode);
    put_octal(h + 108, 8, 0);
    put_octal(h + 116, 8, 0);
    put_octal(h + 124, 12, entry.size);
    put_octal(h + 136, 12, entry.mtime);
    h[156] = entry.type;
    std::memcpy(h + 157, entry.link.data(), entry.link.size());
    std::memcpy(h + 257, "ustar", 5);
    h[262] = '\0';
    h[263] = '0';
    h[264] = '0';
    put_octal(h + 329, 8, 0);
    put_octal(h + 337, 8, 0);

    std::uint64_t sum = unsigned_checksum(h);
    for (std::size_t i = 0; i < 6; ++i) {
        h[148 + 5 - i] = static_cast<char>('0' + (sum & 7));
        sum >>= 3;
    }
    h[154] = '\0';
    h[155] = ' ';
    return header;
}

value n_create(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_fs_read) {
        throw vm_error("tar_create is disabled by sandbox policy", ctx.pc, "security");
    }
    if (!ctx.allow_fs_write) {
        throw vm_error("tar_create is disabled by sandbox policy", ctx.pc, "security");
    }
    object_header* rows = want_list(ctx, args[0], "tar_create");
    std::vector<build_entry> entries;
    entries.reserve(rows->length);
    for (std::uint32_t i = 0; i < rows->length; ++i) {
        object_header* row = want_map(ctx, list_data(rows)[i], "tar_create");
        build_entry entry;

        std::string name;
        bool present = false;
        map_text(ctx, row, "name", name, present);
        if (!present) {
            fail(ctx, "tar_create", "entry is missing a name");
        }
        std::string normalized;
        if (!normalize_relative(name, normalized) || normalized.empty()) {
            fail(ctx, "tar_create", "unsafe entry name: " + name);
        }
        entry.name = normalized;

        std::string type;
        bool has_type = false;
        map_text(ctx, row, "type", type, has_type);
        if (!has_type || type == "file") {
            entry.type = '0';
        } else if (type == "dir" || type == "directory") {
            entry.type = '5';
        } else if (type == "symlink") {
            entry.type = '2';
        } else if (type == "hardlink") {
            entry.type = '1';
        } else {
            fail(ctx, "tar_create", "unknown entry type: " + type);
        }

        std::int64_t number = 0;
        bool has_number = false;
        map_number(ctx, row, "mode", number, has_number);
        if (has_number) {
            if (number < 0 ||
                static_cast<std::uint64_t>(number) > tar_max_mode) {
                fail(ctx, "tar_create",
                     "mode is out of range: " + name);
            }
            entry.mode = static_cast<std::uint64_t>(number);
        } else {
            entry.mode = entry.type == '5' ? 0755 : 0644;
        }

        map_number(ctx, row, "mtime", number, has_number);
        if (has_number) {
            if (number < 0 ||
                static_cast<std::uint64_t>(number) > tar_max_mtime) {
                fail(ctx, "tar_create",
                     "mtime is out of range: " + name);
            }
            entry.mtime = static_cast<std::uint64_t>(number);
        }

        if (entry.type == '1' || entry.type == '2') {
            bool has_link = false;
            map_text(ctx, row, "link", entry.link, has_link);
            if (!has_link || entry.link.empty()) {
                fail(ctx, "tar_create",
                     "a link entry needs a target: " + name);
            }
            if (entry.link.find('\0') != std::string::npos) {
                fail(ctx, "tar_create",
                     "link target contains a null byte: " + name);
            }
        } else if (entry.type == '0') {
            bool has_data = false;
            map_text(ctx, row, "data", entry.data, has_data);
            entry.size = entry.data.size();
            if (entry.size > tar_max_size) {
                fail(ctx, "tar_create",
                     "entry data is too large: " + name);
            }
        }
        entries.push_back(std::move(entry));
    }

    std::string out;
    for (const build_entry& entry : entries) {
        out += make_header(ctx, entry);
        if (entry.type == '0') {
            out += entry.data;
            const std::size_t pad = entry.data.size() % tar_block;
            if (pad != 0) {
                out.append(tar_block - pad, '\0');
            }
        }
    }
    out.append(2 * tar_block, '\0');
    return text(ctx, out);
}

} // namespace

const native_entry tar_native_table[] = {
    {"tar_list", 1, n_list},
    {"tar_read", 2, n_read},
    {"tar_extract", 2, n_extract},
    {"tar_create", 1, n_create},
};

const std::size_t tar_native_count =
    sizeof(tar_native_table) / sizeof(tar_native_table[0]);

} // namespace virex
