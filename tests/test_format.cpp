#include "test_harness.h"

#include "bytecode/assembler.h"
#include "module/encoder.h"
#include "module/vxc_format.h"

#include <cstdint>
// expected tbh
#include <cstdio>
#include <string>
#include <vector>

// gc goes brrr
namespace {

void put_u32(std::vector<std::uint8_t>& b, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) {
        b.push_back(static_cast<std::uint8_t>((v >> (8 * i)) & 0xff));
    }
}

// this comment is for future me
void put_str(std::vector<std::uint8_t>& b, const std::string& s) {
    put_u32(b, static_cast<std::uint32_t>(s.size()));
    b.insert(b.end(), s.begin(), s.end());
}

}

void test_format() {
    using namespace virex;

    vxc_module m;
    m.name = "format_mod";
    m.code = {0x10, 0x20, 0x30, 0x40, 0x50};
    m.global_count = 3;
    m.strings = {"alpha", "beta", ""};
    m.functions.push_back(vxc_function{"main", 0, 2, 2, 0, 5, 8});
    m.functions.push_back(vxc_function{"helper", 2, 1, 3, 5, 9, 6});
    m.lines.push_back(line_info{0, 1});
    m.lines.push_back(line_info{5, 2});
    m.members = {"x", "y", "sum"};
    struct_info point;
    point.name = "Point";
    point.fields = {"x", "y"};
    point.field_index = {0, 1, 0xffff};
    point.method_index = {0xffff, 0xffff, 0};
    m.structs.push_back(point);

    std::vector<std::uint8_t> bytes = encode_vxc(m);
    require(!bytes.empty(), "encode produced bytes");

    vxc_module back;
    require(decode_vxc(bytes.data(), bytes.size(), back), "decode in memory");
    require_eq(back.version, 4, "version is 4");
    require_str(back.name, "format_mod", "name round trip");
    require_eq(static_cast<std::int64_t>(back.code.size()), 5, "code size");
    require_eq(back.code[3], 0x40, "code byte");
    require_eq(back.global_count, 3, "global count");
    require_eq(static_cast<std::int64_t>(back.functions.size()), 2, "function count");
    require_str(back.functions[0].name, "main", "function name");
    require_eq(back.functions[0].arity, 0, "function arity");
    require_eq(back.functions[0].locals, 2, "function locals");
    require_eq(back.functions[0].slots, 2, "function slots");
    require_eq(back.functions[0].entry, 0, "function entry");
    require_eq(back.functions[0].end, 5, "function end");
    require_eq(back.functions[0].max_stack, 8, "function max stack");
    require_str(back.functions[1].name, "helper", "second function name");
    require_eq(static_cast<std::int64_t>(back.lines.size()), 2, "line table count");
    require_eq(back.lines[0].offset, 0, "first line offset");
    require_eq(back.lines[0].line, 1, "first line number");
    require_eq(back.lines[1].line, 2, "second line number");
    require_eq(static_cast<std::int64_t>(back.members.size()), 3, "member count");
    require_str(back.members[2], "sum", "member name");
    require_eq(static_cast<std::int64_t>(back.structs.size()), 1, "struct count");
    require_str(back.structs[0].name, "Point", "struct name");
    require_eq(static_cast<std::int64_t>(back.structs[0].fields.size()), 2,
               "field count");
    require_str(back.structs[0].fields[1], "y", "field name");
    require_eq(back.structs[0].field_index[1], 1, "field index rebuilt");
    require_eq(back.structs[0].method_index[2], 0, "method index rebuilt");
    require_eq(static_cast<std::int64_t>(back.strings.size()), 3, "string count");
    require_str(back.strings[0], "alpha", "first string");
    require_str(back.strings[2], "", "empty string");

    const char* path = "/tmp/virex_test_format.vxc";
    require(write_vxc(path, m), "write to disk");
    vxc_module disk;
    require(read_vxc(path, disk), "read from disk");
    require_str(disk.name, "format_mod", "disk name");
    require_eq(static_cast<std::int64_t>(disk.functions.size()), 2, "disk functions");
    std::remove(path);

    // truncated buffers must fail instead of reading past the end
    for (std::size_t cut = 0; cut + 1 < bytes.size(); cut += 7) {
        std::vector<std::uint8_t> partial(bytes.begin(), bytes.begin() + cut);
        vxc_module bad;
        require(!decode_vxc(partial.data(), partial.size(), bad), "truncated rejected");
    }

    std::vector<std::uint8_t> wrong_magic = bytes;
    wrong_magic[0] = 'x';
    vxc_module bad;
    require(!decode_vxc(wrong_magic.data(), wrong_magic.size(), bad), "bad magic rejected");

    std::vector<std::uint8_t> future = bytes;
    future[4] = 9;
    require(!decode_vxc(future.data(), future.size(), bad), "future version rejected");

    // hand build a version 1 module, the reader has to keep supporting it
    std::vector<std::uint8_t> v1;
    v1.push_back('v');
    v1.push_back('x');
    v1.push_back('c');
    v1.push_back('0');
    v1.push_back(1);
    put_u32(v1, 3);
    v1.push_back(0xAA);
    v1.push_back(0xBB);
    v1.push_back(0xCC);
    put_u32(v1, 2);
    put_str(v1, "one");
    put_str(v1, "two");
    put_str(v1, "legacy");

    vxc_module old;
    require(decode_vxc(v1.data(), v1.size(), old), "version 1 decodes");
    require_eq(old.version, 1, "version 1 marker");
    require_eq(static_cast<std::int64_t>(old.code.size()), 3, "v1 code size");
    require_eq(static_cast<std::int64_t>(old.functions.size()), 0, "v1 has no functions");
    require_eq(old.global_count, 0, "v1 has no globals");
    require_eq(static_cast<std::int64_t>(old.strings.size()), 2, "v1 strings");
    require_str(old.name, "legacy", "v1 name");

    // encoder bridge, program metadata must survive the trip
    program p = assemble(
        ".globals 2\n"
        ".name \"enc_prog\"\n"
        ".function main 0 1\n"
        "  push 1\n"
        "  store_global 0\n"
        "  push 2\n"
        "  ret\n"
        ".function twice 1 0\n"
        "  load_local 0\n"
        "  push 2\n"
        "  mul\n"
        "  ret\n",
        "enc");
    vxc_module enc = program_to_vxc(p);
    require_str(enc.name, "enc_prog", "encoder name");
    require_eq(enc.global_count, 2, "encoder globals");
    require_eq(static_cast<std::int64_t>(enc.functions.size()), 2, "encoder functions");
    require_str(enc.functions[1].name, "twice", "encoder second name");
    require_eq(enc.functions[1].arity, 1, "encoder arity");
    require_eq(enc.functions[1].slots, 1, "encoder slots");

    program rt = vxc_to_program(enc);
    require_str(rt.name, "enc_prog", "decoded program name");
    require_eq(rt.code.size() == p.code.size() ? 1 : 0, 1, "decoded code size");
    require_eq(rt.global_count, 2, "decoded globals");
    require_eq(static_cast<std::int64_t>(rt.functions.size()), 2, "decoded functions");
    require_str(rt.functions[0].name, "main", "decoded function entry");
    require_eq(rt.functions[0].max_stack == p.functions[0].max_stack ? 1 : 0,
               1, "decoded max stack");
}
