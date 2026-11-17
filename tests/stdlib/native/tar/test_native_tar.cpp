#include "test_harness.h"

#include "stdlib/native/eval.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace {

void put_octal(std::string& header, std::size_t at, std::size_t len,
               std::uint64_t value) {
    for (std::size_t i = 0; i < len - 1; ++i) {
        header[at + len - 2 - i] =
            static_cast<char>('0' + (value & 7));
        value >>= 3;
    }
    header[at + len - 1] = '\0';
}

void fix_checksum(std::string& header) {
    for (std::size_t i = 148; i < 156; ++i) {
        header[i] = ' ';
    }
    std::uint64_t sum = 0;
    for (std::size_t i = 0; i < 512; ++i) {
        sum += static_cast<unsigned char>(header[i]);
    }
    for (std::size_t i = 0; i < 6; ++i) {
        header[148 + 5 - i] = static_cast<char>('0' + (sum & 7));
        sum >>= 3;
    }
    header[154] = '\0';
    header[155] = ' ';
}

// builds one ustar header by hand so reading can be checked against bytes that
// this project did not write. when ustar is false the magic stays empty, which
// is the older v7 form.
std::string make_header(const std::string& name, char type,
                        const std::string& link, std::uint64_t size,
                        std::uint32_t mode, std::int64_t mtime, bool ustar,
                        bool signed_sum, const std::string& prefix) {
    std::string header(512, '\0');
    std::memcpy(header.data(), name.data(), name.size());
    put_octal(header, 100, 8, mode);
    put_octal(header, 108, 8, 0);
    put_octal(header, 116, 8, 0);
    put_octal(header, 124, 12, size);
    put_octal(header, 136, 12, static_cast<std::uint64_t>(mtime));
    header[156] = type;
    std::memcpy(header.data() + 157, link.data(), link.size());
    if (ustar) {
        std::memcpy(header.data() + 257, "ustar", 5);
        header[263] = '0';
        header[264] = '0';
    }
    if (!prefix.empty()) {
        std::memcpy(header.data() + 345, prefix.data(), prefix.size());
    }

    std::uint64_t sum = 0;
    if (signed_sum) {
        std::int64_t total = 0;
        for (std::size_t i = 0; i < 512; ++i) {
            total += (i >= 148 && i < 156)
                         ? static_cast<std::int64_t>(' ')
                         : static_cast<std::int64_t>(
                               static_cast<signed char>(header[i]));
        }
        sum = static_cast<std::uint64_t>(total);
    } else {
        for (std::size_t i = 0; i < 512; ++i) {
            sum += (i >= 148 && i < 156)
                       ? static_cast<std::uint64_t>(' ')
                       : static_cast<unsigned char>(header[i]);
        }
    }
    for (std::size_t i = 0; i < 6; ++i) {
        header[148 + 5 - i] = static_cast<char>('0' + (sum & 7));
        sum >>= 3;
    }
    header[154] = '\0';
    header[155] = ' ';
    return header;
}

void append_entry(std::string& archive, const std::string& name,
                  const std::string& data, char type = '0',
                  const std::string& link = "", std::uint32_t mode = 0644,
                  std::int64_t mtime = 0, bool ustar = true,
                  bool signed_sum = false,
                  const std::string& prefix = "") {
    archive += make_header(name, type, link, data.size(), mode, mtime, ustar,
                           signed_sum, prefix);
    archive += data;
    const std::size_t pad = data.size() % 512;
    if (pad != 0) {
        archive.append(512 - pad, '\0');
    }
}

std::string finish_archive(std::string archive) {
    archive.append(1024, '\0');
    return archive;
}

std::string single_entry(const std::string& name, const std::string& data,
                         char type = '0', const std::string& link = "") {
    std::string archive;
    append_entry(archive, name, data, type, link);
    return finish_archive(archive);
}

std::string quote_vx(const std::string& source) {
    static const char* digits = "0123456789abcdef";
    std::string out = "\"";
    for (unsigned char c : source) {
        switch (c) {
        case '\\':
            out += "\\\\";
            break;
        case '"':
            out += "\\\"";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            if (c >= 0x20 && c < 0x7f) {
                out.push_back(static_cast<char>(c));
            } else {
                out += "\\x";
                out.push_back(digits[c >> 4]);
                out.push_back(digits[c & 15]);
            }
            break;
        }
    }
    out += '"';
    return out;
}

std::string repeat(char c, std::size_t n) {
    return std::string(n, c);
}

std::string script(const std::string& body) {
    return "fn main() {\n" + body + "}\n";
}

bool extract_fails(const std::string& archive) {
    return native_test::run_fails(script(
        "  tar_extract(" + quote_vx(archive) +
        ", fs_temp_dir() + \"/tarout\");\n"));
}

} // namespace

void test_native_tar() {
    const std::string main_script = R"VX(fn entry(name) {
    let m = map();
    set(m, "name", name);
    return m;
}

fn main() {
    let a = entry("hello.txt");
    set(a, "data", "hello");
    set(a, "mode", 420);
    set(a, "mtime", 1234567890);
    let d = entry("sub");
    set(d, "type", "dir");
    set(d, "mode", 493);
    set(d, "mtime", 99);
    let b = entry("sub/deep.txt");
    set(b, "data", "deep");
    let empty = entry("empty.txt");
    let ar = tar_create([a, d, b, empty]);
    println(len(ar) % 512);
    println(len(ar));
    for row in tar_list(ar) {
        println(get(row, "name") + " " + get(row, "type") + " " +
                str(get(row, "size")) + " " + str(get(row, "mode")) + " " +
                str(get(row, "mtime")) + " [" + get(row, "link") + "]");
    }
    println(tar_read(ar, "hello.txt"));
    println(tar_read(ar, "sub/deep.txt"));
    println("[" + tar_read(ar, "empty.txt") + "]");

    let dir = fs_temp_dir() + "/out";
    let names = tar_extract(ar, dir);
    println(len(names));
    println(names[0] + "," + names[1] + "," + names[2] + "," + names[3]);
    println(fs_read_bytes(dir + "/hello.txt"));
    println(get(fs_stat(dir + "/hello.txt"), "mode") % 512);
    println(get(fs_stat(dir + "/hello.txt"), "mtime") == 1234567890);
    println(get(fs_stat(dir + "/sub"), "mtime") == 99);
    fs_remove_all(dir);

    let long = "";
    for i in range(0, 60) {
        long += "a";
    }
    let deep = entry(long + "/" + long + "/file.txt");
    set(deep, "data", "long");
    let long_ar = tar_create([deep]);
    println(get(tar_list(long_ar)[0], "name") == get(deep, "name"));
    println(tar_read(long_ar, long + "/" + long + "/file.txt"));

    let link = entry("hello.link");
    set(link, "type", "symlink");
    set(link, "link", "hello.txt");
    let link_ar = tar_create([link]);
    println(get(tar_list(link_ar)[0], "type"));
    println(get(tar_list(link_ar)[0], "link"));

    let hard = entry("hard.txt");
    set(hard, "type", "hardlink");
    set(hard, "link", "hello.txt");
    let hard_ar = tar_create([hard]);
    println(get(tar_list(hard_ar)[0], "type"));
    println(get(tar_list(hard_ar)[0], "link"));

    println(len(tar_create([])));
    println(len(tar_list(tar_create([]))));
}
)VX";

    require_str(native_test::eval_output(main_script),
                "0\n4096\n"
                "hello.txt file 5 420 1234567890 []\n"
                "sub dir 0 493 99 []\n"
                "sub/deep.txt file 4 420 0 []\n"
                "empty.txt file 0 420 0 []\n"
                "hello\ndeep\n[]\n"
                "4\nhello.txt,sub,sub/deep.txt,empty.txt\n"
                "hello\n420\n1\n1\n"
                "1\nlong\nsymlink\nhello.txt\nlink\nhello.txt\n"
                "1024\n0\n",
                "tar writing, listing, reading and extraction agree");

    // a v7 header has no magic, so the parser must fall back to the name field
    // and ignore the prefix area.
    const std::string v7 = single_entry("old.txt", "old");
    require_str(native_test::eval_output(script(
                    "  let a = " + quote_vx(v7) + ";\n"
                    "  println(get(tar_list(a)[0], \"name\"));\n"
                    "  println(tar_read(a, \"old.txt\"));\n")),
                "old.txt\nold\n",
                "a v7 header without magic is read");

    std::string prefixed;
    append_entry(prefixed, "part.txt", "p", '0', "", 0644, 0, true, false,
                 "pre/fix");
    prefixed = finish_archive(prefixed);
    require_str(native_test::eval_output(script(
                    "  let a = " + quote_vx(prefixed) + ";\n"
                    "  println(get(tar_list(a)[0], \"name\"));\n"
                    "  println(tar_read(a, \"pre/fix/part.txt\"));\n")),
                "pre/fix/part.txt\np\n",
                "the prefix field joins the name");

    // gnu tar stores large numbers in base 256, marked by a high first byte
    std::string base256;
    append_entry(base256, "big.txt", "abc");
    std::string base256_header = base256.substr(0, 512);
    base256_header[124] = static_cast<char>(0x80);
    for (std::size_t i = 125; i < 136; ++i) {
        base256_header[i] = '\0';
    }
    base256_header[135] = 3;
    fix_checksum(base256_header);
    const std::string base256_archive =
        finish_archive(base256_header + "abc" +
                       std::string(512 - 3, '\0'));
    require_str(native_test::eval_output(script(
                    "  let a = " + quote_vx(base256_archive) + ";\n"
                    "  println(get(tar_list(a)[0], \"size\"));\n"
                    "  println(tar_read(a, \"big.txt\"));\n")),
                "3\nabc\n",
                "a base 256 size field is decoded");

    // some old tools store a signed checksum, which is smaller by 256 for each
    // byte above 0x7f in the header
    std::string signed_name;
    append_entry(signed_name, "caf\xe9.txt", "z", '0', "", 0644, 0, true,
                 true);
    signed_name = finish_archive(signed_name);
    require_eq(native_test::eval_int(script(
                   "  let a = " + quote_vx(signed_name) + ";\n"
                   "  return tar_read(a, \"caf\xe9.txt\") == \"z\";\n")),
               1, "a signed header checksum is accepted");

    // names are normalized during extraction, and a root directory entry is
    // skipped instead of writing the destination itself
    std::string messy;
    append_entry(messy, ".", "", '5');
    append_entry(messy, "./a/./one.txt", "first");
    append_entry(messy, "b//two.txt", "second");
    messy.append(1024, '\0');
    require_str(native_test::eval_output(script(
                    "  let dir = fs_temp_dir() + \"/messy\";\n"
                    "  let names = tar_extract(" + quote_vx(messy) +
                    ", dir);\n"
                    "  println(len(names));\n"
                    "  println(names[0] + \",\" + names[1]);\n"
                    "  println(fs_read_bytes(dir + \"/a/one.txt\"));\n"
                    "  println(fs_read_bytes(dir + \"/b/two.txt\"));\n"
                    "  fs_remove_all(dir);\n")),
                "2\na/one.txt,b/two.txt\nfirst\nsecond\n",
                "extraction normalizes dot and empty components");

    // duplicate names follow the usual tar rule: the last entry wins
    std::string duplicate;
    append_entry(duplicate, "same.txt", "one");
    append_entry(duplicate, "same.txt", "two");
    duplicate = finish_archive(duplicate);
    require_str(native_test::eval_output(script(
                    "  let a = " + quote_vx(duplicate) + ";\n"
                    "  println(tar_read(a, \"same.txt\"));\n"
                    "  let dir = fs_temp_dir() + \"/dup\";\n"
                    "  let names = tar_extract(a, dir);\n"
                    "  println(len(names));\n"
                    "  println(fs_read_bytes(dir + \"/same.txt\"));\n"
                    "  fs_remove_all(dir);\n")),
                "two\n2\ntwo\n",
                "the last duplicate entry wins");

    // listing reports hostile names as they are, but extraction refuses them
    for (const std::string& name :
         {std::string("../evil.txt"), std::string("/abs.txt"),
          std::string("a/../../b.txt")}) {
        const std::string archive = single_entry(name, "x");
        require_str(native_test::eval_output(script(
                        "  println(get(tar_list(" + quote_vx(archive) +
                        ")[0], \"name\"));\n")),
                    name + "\n", "listing reports the stored name");
        require(extract_fails(archive),
                "extraction refuses a name outside the destination: " + name);
    }

    // a pre-existing symlink inside the destination must not redirect an
    // extraction. the old path based writer only checked the final component.
    {
        const std::string escape = single_entry("link/pwned.txt", "evil");
        require_str(
            native_test::eval_output(script(
                "  let dir = fs_temp_dir() + \"/tar_escape\";\n"
                "  fs_remove_all(dir);\n"
                "  fs_mkdir_all(dir + \"/dest\");\n"
                "  fs_mkdir_all(dir + \"/outside\");\n"
                "  fs_symlink(\"../outside\", dir + \"/dest/link\");\n"
                "  let failed = 0;\n"
                "  try { tar_extract(" + quote_vx(escape) +
                ", dir + \"/dest\"); }\n"
                "  catch (e) { failed = 1; }\n"
                "  let leaked = 0;\n"
                "  try { fs_stat(dir + \"/outside/pwned.txt\"); leaked = 1; }\n"
                "  catch (e) { leaked = 0; }\n"
                "  println(failed);\n"
                "  println(leaked);\n"
                "  fs_remove_all(dir);\n")),
            "1\n0\n", "an intermediate symlink cannot redirect extraction");
    }

    const std::string symlink = single_entry("l", "", '2', "target");    const std::string hardlink = single_entry("h", "", '1', "target");
    const std::string fifo = single_entry("p", "", '6');
    require_str(native_test::eval_output(script(
                    "  let a = " + quote_vx(symlink) + ";\n"
                    "  let b = " + quote_vx(hardlink) + ";\n"
                    "  let c = " + quote_vx(fifo) + ";\n"
                    "  println(get(tar_list(a)[0], \"type\"));\n"
                    "  println(get(tar_list(b)[0], \"type\"));\n"
                    "  println(get(tar_list(c)[0], \"type\"));\n")),
                "symlink\nlink\nfifo\n", "entry types are named");
    require(extract_fails(symlink), "extraction refuses a symlink");
    require(extract_fails(hardlink), "extraction refuses a hard link");
    require(extract_fails(fifo), "extraction refuses a fifo");

    // malformed archives
    const std::string good = single_entry("keep.txt", "keep");
    require(native_test::run_fails(script(
                "  tar_list(\"abc\");\n")),
            "a header shorter than a block raises");
    require(native_test::run_fails(script(
                "  tar_list(" + quote_vx(good.substr(0, 400)) + ");\n")),
            "a truncated header raises");
    require(native_test::run_fails(script(
                "  tar_list(" + quote_vx(good) + " + \"junk\");\n")),
            "data after the end marker raises");
    {
        std::string bad = good;
        bad[0] = 'x';
        require(native_test::run_fails(script(
                    "  tar_list(" + quote_vx(bad) + ");\n")),
                "a header checksum mismatch raises");
    }
    {
        std::string missing_data = make_header("gone.txt", '0', "", 600, 0644,
                                               0, true, false, "");
        require(native_test::run_fails(script(
                    "  tar_list(" + quote_vx(missing_data) + ");\n")),
                "entry data shorter than the declared size raises");
    }
    {
        std::string pax = make_header("PaxHeaders/x", 'x', "", 0, 0644, 0,
                                      true, false, "");
        require(native_test::run_fails(script(
                    "  tar_list(" + quote_vx(pax) + ");\n")),
                "a pax extended header is rejected");
    }
    {
        std::string magic = make_header("m.txt", '0', "", 0, 0644, 0, true,
                                        false, "");
        std::memcpy(magic.data() + 257, "junk!!", 6);
        fix_checksum(magic);
        require(native_test::run_fails(script(
                    "  tar_list(" + quote_vx(magic) + ");\n")),
                "an unknown header magic is rejected");
    }

    require(native_test::run_fails(script(
                "  tar_read(" + quote_vx(good) + ", \"missing.txt\");\n")),
            "reading a missing entry raises");
    require(native_test::run_fails(script(
                "  tar_read(" + quote_vx(single_entry("d", "", '5')) +
                ", \"d\");\n")),
            "reading a directory entry raises");
    require(native_test::run_fails(script(
                "  tar_extract(" + quote_vx(good) + ", \"\");\n")),
            "an empty extraction destination raises");
    require(native_test::run_fails(script("  tar_list(1);\n")),
            "tar_list expects text");
    require(native_test::run_fails(script("  tar_read(1, \"a\");\n")),
            "tar_read expects an archive string");
    require(native_test::run_fails(script(
                "  tar_read(" + quote_vx(good) + ", 1);\n")),
            "tar_read expects a name string");
    require(native_test::run_fails(script("  tar_extract(1, \"x\");\n")),
            "tar_extract expects an archive string");
    require(native_test::run_fails(script(
                "  tar_extract(" + quote_vx(good) + ", 1);\n")),
            "tar_extract expects a destination string");

    // writer validation
    require(native_test::run_fails(script("  tar_create(1);\n")),
            "tar_create expects a list");
    require(native_test::run_fails(script("  tar_create([1]);\n")),
            "every entry must be a map");
    require(native_test::run_fails(script(
                "  let m = map(); tar_create([m]);\n")),
            "an entry must have a name");
    require(native_test::run_fails(script(
                "  let m = map(); set(m, \"name\", 1); tar_create([m]);\n")),
            "an entry name must be text");
    require(native_test::run_fails(script(
                "  let m = map(); set(m, \"name\", \"\"); tar_create([m]);\n")),
            "an entry name cannot be empty");
    require(native_test::run_fails(script(
                "  let m = map(); set(m, \"name\", \"/abs\");\n"
                "  tar_create([m]);\n")),
            "an absolute entry name is refused");
    require(native_test::run_fails(script(
                "  let m = map(); set(m, \"name\", \"../up\");\n"
                "  tar_create([m]);\n")),
            "an archive name cannot climb out");
    require(native_test::run_fails(script(
                "  let m = map(); set(m, \"name\", \"x\");\n"
                "  set(m, \"type\", \"other\"); tar_create([m]);\n")),
            "an unknown entry type raises");
    require(native_test::run_fails(script(
                "  let m = map(); set(m, \"name\", \"x\");\n"
                "  set(m, \"type\", 1); tar_create([m]);\n")),
            "an entry type must be text");
    require(native_test::run_fails(script(
                "  let m = map(); set(m, \"name\", \"x\");\n"
                "  set(m, \"mode\", -1); tar_create([m]);\n")),
            "a negative mode raises");
    require(native_test::run_fails(script(
                "  let m = map(); set(m, \"name\", \"x\");\n"
                "  set(m, \"mode\", 4096); tar_create([m]);\n")),
            "a mode above the permission bits raises");
    require(native_test::run_fails(script(
                "  let m = map(); set(m, \"name\", \"x\");\n"
                "  set(m, \"mode\", \"rw\"); tar_create([m]);\n")),
            "a mode must be an int");
    require(native_test::run_fails(script(
                "  let m = map(); set(m, \"name\", \"x\");\n"
                "  set(m, \"mtime\", -1); tar_create([m]);\n")),
            "a negative mtime raises");
    require(native_test::run_fails(script(
                "  let m = map(); set(m, \"name\", \"x\");\n"
                "  set(m, \"data\", 1); tar_create([m]);\n")),
            "entry data must be text");
    require(native_test::run_fails(script(
                "  let m = map(); set(m, \"name\", \"l\");\n"
                "  set(m, \"type\", \"symlink\"); tar_create([m]);\n")),
            "a symlink needs a target");
    require(native_test::run_fails(script(
                "  let m = map(); set(m, \"name\", \"l\");\n"
                "  set(m, \"type\", \"symlink\");\n"
                "  set(m, \"link\", " + quote_vx(repeat('a', 101)) +
                "); tar_create([m]);\n")),
            "a link target longer than a hundred bytes raises");
    require(native_test::run_fails(script(
                "  let m = map(); set(m, \"name\", " +
                quote_vx(repeat('a', 150)) + "); tar_create([m]);\n")),
            "a name that cannot fit the ustar fields raises");
    require(native_test::run_fails(script(
                "  let m = map(); set(m, \"name\", " +
                quote_vx(repeat('a', 140) + "/" + repeat('b', 140)) +
                "); tar_create([m]);\n")),
            "a name longer than the ustar limit raises");
}
