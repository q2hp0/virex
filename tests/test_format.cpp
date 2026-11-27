#include "test_harness.h"

#include "bytecode/assembler.h"
#include "bytecode/disassembler.h"
#include "bytecode/opcode.h"
#include "common/checksum.h"
#include "module/encoder.h"
#include "module/vxc_format.h"
#include "stdlib/native/native.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

void put_u32(std::vector<std::uint8_t>& b, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) {
        b.push_back(static_cast<std::uint8_t>((v >> (8 * i)) & 0xff));
    }
}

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
    m.native_names = {"print", "my_add", ""};
    m.functions.push_back(vxc_function{"main", 0, 0, 2, 2, 0, 5, 8});
    m.functions.push_back(vxc_function{"helper", 2, 1, 1, 3, 5, 9, 6});
    m.lines.push_back(line_info{0, 1, 0});
    m.lines.push_back(line_info{5, 2, 1});
    m.files = {"main.vx", "lib/util.vx"};
    m.members = {"x", "y", "sum"};
    struct_info point;
    point.name = "Point";
    point.fields = {"x", "y"};
    point.field_types = {"int", "record:Point"};
    point.field_index = {0, 1, 0xffff};
    point.method_index = {0xffff, 0xffff, 0};
    m.structs.push_back(point);

    std::vector<std::uint8_t> bytes = encode_vxc(m);
    require(!bytes.empty(), "encode produced bytes");

    vxc_module back;
    require(decode_vxc(bytes.data(), bytes.size(), back), "decode in memory");
    require_eq(back.version, 8, "version is 8");
    require_str(back.name, "format_mod", "name round trip");
    require_eq(static_cast<std::int64_t>(back.code.size()), 5, "code size");
    require_eq(back.code[3], 0x40, "code byte");
    require_eq(back.global_count, 3, "global count");
    require_eq(static_cast<std::int64_t>(back.functions.size()), 2, "function count");
    require_str(back.functions[0].name, "main", "function name");
    require_eq(back.functions[0].arity, 0, "function arity");
    require_eq(back.functions[0].min_arity, 0, "function minimum arity");
    require_eq(back.functions[0].locals, 2, "function locals");
    require_eq(back.functions[0].slots, 2, "function slots");
    require_eq(back.functions[0].entry, 0, "function entry");
    require_eq(back.functions[0].end, 5, "function end");
    require_eq(back.functions[0].max_stack, 8, "function max stack");
    require_str(back.functions[1].name, "helper", "second function name");
    require_eq(back.functions[1].min_arity, 1, "second minimum arity");
    require_eq(static_cast<std::int64_t>(back.lines.size()), 2, "line table count");
    require_eq(back.lines[0].offset, 0, "first line offset");
    require_eq(back.lines[0].line, 1, "first line number");
    require_eq(back.lines[1].line, 2, "second line number");
    require_eq(back.lines[1].file, 1, "second line keeps its file id");
    require_eq(static_cast<std::int64_t>(back.files.size()), 2, "file count");
    require_str(back.files[1], "lib/util.vx", "file name round trip");
    require_eq(static_cast<std::int64_t>(back.members.size()), 3, "member count");
    require_str(back.members[2], "sum", "member name");
    require_eq(static_cast<std::int64_t>(back.structs.size()), 1, "struct count");
    require_str(back.structs[0].name, "Point", "struct name");
    require_eq(static_cast<std::int64_t>(back.structs[0].fields.size()), 2,
               "field count");
    require_str(back.structs[0].fields[1], "y", "field name");
    require_eq(static_cast<std::int64_t>(back.structs[0].field_types.size()), 2,
               "field type count");
    require_str(back.structs[0].field_types[0], "int", "field type round trip");
    require_str(back.structs[0].field_types[1], "record:Point",
                "record field type round trip");
    require_eq(back.structs[0].field_index[1], 1, "field index rebuilt");
    require_eq(back.structs[0].method_index[2], 0, "method index rebuilt");
    require_eq(static_cast<std::int64_t>(back.strings.size()), 3, "string count");
    require_str(back.strings[0], "alpha", "first string");
    require_str(back.strings[2], "", "empty string");
    require_eq(static_cast<std::int64_t>(back.native_names.size()), 3,
               "native name count");
    require_str(back.native_names[0], "print", "native name round trip");
    require_str(back.native_names[1], "my_add", "second native name");
    require_str(back.native_names[2], "", "empty native name preserved");

    auto read_u32 = [&](const std::vector<std::uint8_t>& b, std::size_t at) {
        return static_cast<std::uint32_t>(b[at]) |
               (static_cast<std::uint32_t>(b[at + 1]) << 8) |
               (static_cast<std::uint32_t>(b[at + 2]) << 16) |
               (static_cast<std::uint32_t>(b[at + 3]) << 24);
    };
    auto strip_min_arity = [&](std::vector<std::uint8_t>& b) {
        std::size_t at = 9 + read_u32(b, 5) + 4;
        const std::uint32_t funcs = read_u32(b, at);
        at += 4;
        std::vector<std::size_t> positions;
        for (std::uint32_t i = 0; i < funcs; ++i) {
            at += 4 + read_u32(b, at); // name length and name
            at += 2;                   // arity stays in the old layout
            positions.push_back(at);
            at += 18; // min_arity, locals, slots, entry, end, max_stack
        }
        for (auto it = positions.rbegin(); it != positions.rend(); ++it) {
            b.erase(b.begin() + *it, b.begin() + *it + 2);
        }
    };

    // a v6 artifact has neither a min_arity field nor a native name table.
    // strip both from the v8 encoding and flip the version byte, then check
    // the reader still lands on the module name and restores the old arity.
    vxc_module legacy = m;
    legacy.native_names.clear();
    std::vector<std::uint8_t> v6bytes = encode_vxc(legacy);
    strip_min_arity(v6bytes);
    const std::size_t name_len_at =
        v6bytes.size() - legacy.name.size() - 4;
    const std::size_t native_count_at = name_len_at - 4;
    v6bytes.erase(v6bytes.begin() + native_count_at,
                  v6bytes.begin() + native_count_at + 4);
    v6bytes[4] = 6;
    vxc_module old6;
    require(decode_vxc(v6bytes.data(), v6bytes.size(), old6), "version 6 decodes");
    require_eq(old6.version, 6, "version 6 marker");
    require_eq(static_cast<std::int64_t>(old6.native_names.size()), 0,
               "old module has no native names");
    require_eq(old6.functions[0].min_arity, 0, "old main keeps its arity");
    require_eq(old6.functions[1].min_arity, 2, "old helper keeps its arity");
    require_str(old6.name, "format_mod", "old module name survives");

    // version 7 keeps the native name table but still has no minimum arity
    std::vector<std::uint8_t> v7bytes = encode_vxc(m);
    strip_min_arity(v7bytes);
    v7bytes[4] = 7;
    vxc_module old7;
    require(decode_vxc(v7bytes.data(), v7bytes.size(), old7), "version 7 decodes");
    require_eq(old7.version, 7, "version 7 marker");
    require_eq(static_cast<std::int64_t>(old7.native_names.size()), 3,
               "version 7 keeps native names");
    require_eq(old7.functions[1].min_arity, 2, "version 7 keeps full arity");
    require_str(old7.name, "format_mod", "version 7 name survives");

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

    // counts are attacker controlled. a huge count must be rejected before it
    // can drive a reserve, and must never escape the bounds of the buffer.
    {
        std::vector<std::uint8_t> huge_globals = bytes;
        const std::uint32_t max = 0xffffffffu;
        for (int i = 0; i < 4; ++i) {
            huge_globals[14 + i] = static_cast<std::uint8_t>((max >> (8 * i)) & 0xff);
        }
        vxc_module bad;
        require(!decode_vxc(huge_globals.data(), huge_globals.size(), bad),
                "an unbounded global count is rejected");

        std::vector<std::uint8_t> huge_funcs = bytes;
        for (int i = 0; i < 4; ++i) {
            huge_funcs[18 + i] = static_cast<std::uint8_t>((max >> (8 * i)) & 0xff);
        }
        require(!decode_vxc(huge_funcs.data(), huge_funcs.size(), bad),
                "an unbounded function count is rejected");
    }

    // a hostile module cannot claim to accept more optional arguments than
    // the function has slots
    std::vector<std::uint8_t> bad_min = bytes;
    std::size_t bad_at = 9 + read_u32(bad_min, 5) + 4;
    bad_at += 4;                              // function count
    bad_at += 4 + read_u32(bad_min, bad_at);  // first name
    bad_at += 2;                              // arity
    bad_min[bad_at] = 3;
    vxc_module rejected;
    require(!decode_vxc(bad_min.data(), bad_min.size(), rejected),
            "minimum arity above arity is rejected");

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

    // version 4 line entries have no file column, and decoding them must not
    // invent one
    std::vector<std::uint8_t> v4;
    v4.insert(v4.end(), {'v', 'x', 'c', '0'});
    v4.push_back(4);
    put_u32(v4, 2);
    v4.push_back(0xAA);
    v4.push_back(0xBB);
    put_u32(v4, 0);
    put_u32(v4, 0);
    put_u32(v4, 1);
    put_u32(v4, 0);
    put_u32(v4, 7);
    put_u32(v4, 0);
    put_u32(v4, 0);
    put_u32(v4, 0);
    put_str(v4, "old4");

    vxc_module old4;
    require(decode_vxc(v4.data(), v4.size(), old4), "version 4 decodes");
    require_eq(old4.version, 4, "version 4 marker");
    require_eq(static_cast<std::int64_t>(old4.files.size()), 0,
               "version 4 has no file table");
    require_eq(old4.lines[0].line, 7, "version 4 line survives");
    require_eq(old4.lines[0].file, 0, "version 4 line has no file");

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

    // a .file directive names the source a later .line belongs to, and the
    // disassembler has to put it back where the assembler can read it
    program multi = assemble(
        ".name \"multi\"\n"
        ".function main 0 0\n"
        ".file \"main.vx\"\n"
        ".line 3\n"
        "  push 1\n"
        ".file \"lib/util.vx\"\n"
        ".line 9\n"
        "  pop\n"
        "  ret\n",
        "multi");
    require_eq(static_cast<std::int64_t>(multi.files.size()), 2, "two files");
    require_str(multi.files[1], "lib/util.vx", "second file name");
    require_eq(static_cast<std::int64_t>(multi.lines.size()), 2, "two line entries");
    require_eq(multi.lines[0].file, 0, "first line file");
    require_eq(multi.lines[1].file, 1, "second line file");

    std::string dump = disassemble(multi, disasm_style::assembly);
    require(dump.find(".file \"lib/util.vx\"") != std::string::npos,
            "assembly dump carries the file name");
    program multi_round = assemble(dump, "multi");
    require_eq(static_cast<std::int64_t>(multi_round.files.size()), 2,
               "file table survives a round trip");
    require_str(multi_round.files[1], "lib/util.vx", "round trip file name");
    require_eq(multi_round.lines[1].file, 1, "round trip file id");

    // a checkout path is not part of the program, so the same module encoded
    // from two directories must land on one canonical byte string
    vxc_module relocated = enc;
    relocated.name = "somewhere/else/enc_prog";
    std::vector<std::uint8_t> image_a = encode_vxc(enc);
    std::vector<std::uint8_t> image_b = encode_vxc(relocated);
    require(image_a == image_b, "artifact bytes ignore the build directory");

    vxc_module canonical;
    require(decode_vxc(image_b.data(), image_b.size(), canonical),
            "canonical image decodes");
    require_str(canonical.name, "enc_prog", "canonical name keeps the basename");
    require_str(sha256_hex(image_a.data(), image_a.size()),
                sha256_hex(image_b.data(), image_b.size()),
                "canonical images seal to one digest");

    p.name = "somewhere/else/enc_prog";
    std::string plain = disassemble(p, disasm_style::assembly);
    require(plain.find(".name \"enc_prog\"") != std::string::npos,
            "assembly dump carries the basename too");

    // a saved module can be relocated by native name when the host registers
    // natives in a different order. this is the .vxc portability path for
    // extern fn / dynamic bindings.
    register_native_entries({
        {"__vx_reloc_probe", 1,
         [](native_context&, const value*, std::size_t) -> value {
             return null_value;
         }},
    });
    const int want_native = native_id("__vx_reloc_probe");
    require(want_native >= 0, "reloc probe native registered");
    program stale = assemble(
        ".function main 0 0\n"
        "call_native \"__vx_reloc_probe\" 1\n"
        "ret\n",
        "reloc");
    require_eq(static_cast<std::int64_t>(stale.native_names.size()),
               static_cast<std::int64_t>(want_native) + 1,
               "assembler records native names");
    // pretend this artifact came from a host where the probe was slot zero
    stale.native_names.assign(1, "__vx_reloc_probe");
    stale.code[1] = 0;
    stale.code[2] = 0;
    require(relocate_native_slots(stale), "native slots relocate");
    const instruction relocated_call = decode(stale.code.data(), stale.code.size(), 0);
    require_eq(static_cast<std::int64_t>(relocated_call.slot), want_native,
               "stale native id is repaired by name");

    // an extern can be compiled before its host binding exists. the assembler
    // records the name through an unbound stub, then a later real registration
    // replaces that stub and relocation resolves to the live native.
    native_ensure_registered("__vx_late_bind", 1, 1, 1);
    const int late_id = native_id("__vx_late_bind");
    require(late_id >= 0, "late binding stub registered");
    const native_entry* stub = native_by_id(static_cast<std::size_t>(late_id));
    require(stub != nullptr && native_is_unbound_stub(stub->fn),
            "late binding starts unbound");

    register_native_entries({
        {"__vx_late_bind", 1,
         [](native_context&, const value*, std::size_t) -> value {
             return null_value;
         }},
    });
    const int bound_id = native_id("__vx_late_bind");
    require_eq(bound_id, late_id, "late replacement keeps native id");
    const native_entry* live = native_by_id(static_cast<std::size_t>(bound_id));
    require(live != nullptr && !native_is_unbound_stub(live->fn),
            "late binding replaced the stub");

    program late = assemble(
        ".function main 0 0\n"
        "call_native \"__vx_late_bind\" 1\n"
        "ret\n",
        "late");
    late.native_names.assign(1, "__vx_late_bind");
    late.code[1] = 0;
    late.code[2] = 0;
    require(relocate_native_slots(late), "late native slots relocate");
    const instruction late_call = decode(late.code.data(), late.code.size(), 0);
    require_eq(static_cast<std::int64_t>(late_call.slot), bound_id,
               "late binding resolves after host registration");
}
