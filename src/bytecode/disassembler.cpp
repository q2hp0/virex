#include "bytecode/disassembler.h"

#include "bytecode/opcode.h"
#include "common/error.h"

#include <cstdio>
#include <iomanip>
#include <sstream>

namespace virex {

namespace {

std::string escape_bytes(const std::uint8_t* p, std::uint32_t n) {
    std::string out;
    for (std::uint32_t i = 0; i < n; ++i) {
        unsigned char c = p[i];
        switch (c) {
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        case '\\': out += "\\\\"; break;
        case '"': out += "\\\""; break;
        default:
            if (c < 32 || c > 126) {
                char buf[8];
                std::snprintf(buf, sizeof(buf), "\\x%02x", c);
                out += buf;
            } else {
                out.push_back(static_cast<char>(c));
            }
        }
    }
    return out;
}

std::string num(std::uint64_t v) {
    std::ostringstream s;
    s << v;
    return s.str();
}

}

std::string disassemble(const program& p) {
    std::ostringstream out;
    out << "; " << p.name << "\n";
    if (p.global_count != 0) {
        out << "; globals " << p.global_count << "\n";
    }

    for (const auto& f : p.functions) {
        out << "\n.function " << f.name << " " << f.arity << " " << f.locals
            << " ; entry " << f.entry << ", end " << f.end
            << ", max_stack " << f.max_stack << "\n";
        std::uint32_t pc = f.entry;
        while (pc < f.end) {
            instruction in = decode(p.code.data(), p.code.size(), pc);
            out << "  " << std::setw(4) << std::setfill('0') << pc << "  "
                << std::setfill(' ') << std::left << std::setw(28)
                << hex_bytes(p.code.data() + in.offset, in.size) << std::right
                << "  " << op_name(in.code);

            switch (in.code) {
            case op::push_int:
                out << " " << in.imm;
                break;
            case op::push_string:
                out << " \"" << escape_bytes(in.data, in.data_len) << "\"";
                break;
            case op::load_local:
            case op::store_local:
            case op::load_global:
            case op::store_global:
                out << " " << in.slot;
                break;
            case op::jmp:
            case op::jz:
            case op::jnz:
            case op::try_begin:
                out << " " << in.target;
                break;
            case op::call:
                out << " " << (in.fn < p.functions.size() ? p.functions[in.fn].name
                                                          : "?" + num(in.fn))
                    << " " << in.argc;
                break;
            case op::new_list:
                out << " " << in.count;
                break;
            default:
                break;
            }
            out << "\n";
            pc += in.size;
        }
    }
    return out.str();
}

}
