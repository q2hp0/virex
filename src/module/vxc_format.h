#pragma once

#include "bytecode/program.h"

#include <cstdint>
#include <string>
#include <vector>

namespace virex {

// virex compiled module. layout:
//   magic(4) "vxc0" | version(1) | code_len(4) | code bytes
//   global_count(4) | function_count(4)
//   per function: name_len(4) name | arity(2) [min_arity(2) version 8+]
//                 locals(2) slots(2)
//                 entry(4) end(4) max_stack(4)
//   file_count(4) | [file_len(4) bytes]...               (version 5+)
//   line_count(4) | per line: offset(4) line(4) file(4)  (version 5+)
//   member_count(4) | [member_len(4) bytes]...           (version 4+)
//   struct_count(4) | per struct:
//       name_len(4) name | field_count(4) [field_len(4) bytes]...
//       type_count(4) [type_len(4) descriptor]...        (version 6+)
//       method_count(4) | [member_id(2) function_id(2)]...
//   string_count(4) | [string_len(4) bytes]...
//   native_name_count(4) | [name_len(4) bytes]...         (version 7+)
//   name_len(4) | name bytes
//
// version 1 files have no function table or global count, the reader still
// accepts them so old artifacts keep loading. version 2 added the function
// table, version 3 added the source line table used by the debugger, version 4
// added record types and their member name tables, version 5 put a file name
// next to every line so a multi-module build can name the source it came from,
// version 6 added one type descriptor per record field, version 7 added the
// native name table used to relocate extern/dynamic native slots, version 8
// added each function's minimum arity for default parameters.

struct vxc_function {
    std::string name;
    std::uint16_t arity = 0;
    std::uint16_t min_arity = 0;
    std::uint16_t locals = 0;
    std::uint16_t slots = 0;
    std::uint32_t entry = 0;
    std::uint32_t end = 0;
    std::uint32_t max_stack = 0;
};

struct vxc_module {
    std::uint8_t version = 8;
    std::vector<std::uint8_t> code;
    std::vector<vxc_function> functions;
    std::vector<std::string> files;
    std::vector<line_info> lines;
    std::vector<std::string> members;
    std::vector<struct_info> structs;
    std::uint32_t global_count = 0;
    std::vector<std::string> strings;
    std::vector<std::string> native_names;
    std::string name;
};

bool write_vxc(const std::string& path, const vxc_module& mod);
bool read_vxc(const std::string& path, vxc_module& out);

// in memory helpers, handy for tests and for embedding the format
std::vector<std::uint8_t> encode_vxc(const vxc_module& mod);
bool decode_vxc(const std::uint8_t* data, std::size_t size, vxc_module& out);

}
