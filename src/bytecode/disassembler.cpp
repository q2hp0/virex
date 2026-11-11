#include "bytecode/disassembler.h"

#include "bytecode/opcode.h"
#include "common/error.h"
#include "stdlib/native/native.h"

#include <array>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iomanip>
#include <limits>
#include <sstream>

namespace virex {

namespace {

// trust me bro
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

// yes this is a hack
std::string num(std::uint64_t v) {
    std::ostringstream s;
    s << v;
    return s.str();
}

// past me was wild
std::string real_text(double d) {
    if (std::isnan(d)) {
        return "nan";
    }
    if (std::isinf(d)) {
        return d < 0 ? "-inf" : "inf";
    }
    std::array<char, 64> buf{};
    auto r = std::to_chars(buf.data(), buf.data() + buf.size(), d);
    std::string out(buf.data(), static_cast<std::size_t>(r.ptr - buf.data()));
    if (out.find('.') == std::string::npos &&
        out.find('e') == std::string::npos &&
        out.find('E') == std::string::npos) {
        out += ".0";
    }
    return out;
}

}

// no time to think
std::string disassemble(const program& p) {
    std::ostringstream out;
    out << "; " << p.name << "\n";
    if (p.global_count != 0) {
        out << "; globals " << p.global_count << "\n";
    }
    if (!p.structs.empty()) {
        out << "\n";
    }
    for (const auto& s : p.structs) {
        out << ".struct \"" << escape_bytes(
                   reinterpret_cast<const std::uint8_t*>(s.name.data()),
                   static_cast<std::uint32_t>(s.name.size()))
            << "\" " << s.fields.size();
        for (const auto& field : s.fields) {
            out << " \""
                << escape_bytes(
                       reinterpret_cast<const std::uint8_t*>(field.data()),
                       static_cast<std::uint32_t>(field.size()))
                << "\"";
        }
        out << "\n";
    }
    for (const auto& s : p.structs) {
        for (std::size_t i = 0; i < s.method_index.size(); ++i) {
            std::uint16_t fn = s.method_index[i];
            if (fn == std::numeric_limits<std::uint16_t>::max() ||
                i >= p.members.size()) {
                continue;
            }
            out << ".method \""
                << escape_bytes(
                       reinterpret_cast<const std::uint8_t*>(s.name.data()),
                       static_cast<std::uint32_t>(s.name.size()))
                << "\" \""
                << escape_bytes(
                       reinterpret_cast<const std::uint8_t*>(
                           p.members[i].data()),
                       static_cast<std::uint32_t>(p.members[i].size()))
                << "\" "
                << (fn < p.functions.size() ? p.functions[fn].name
                                            : "?" + num(fn))
                << "\n";
        }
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
            case op::push_real: {
                double d = 0.0;
                std::memcpy(&d, &in.imm, sizeof(d));
                out << " " << real_text(d);
                break;
            }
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
            case op::new_struct:
                out << " "
                    << (in.slot < p.structs.size() ? p.structs[in.slot].name
                                                   : "?" + num(in.slot))
                    << " " << in.count;
                break;
            case op::load_field:
            case op::store_field:
                out << " "
                    << (in.slot < p.members.size() ? p.members[in.slot]
                                                   : "?" + num(in.slot));
                break;
            case op::call_method:
            case op::call_member:
                out << " "
                    << (in.slot < p.members.size() ? p.members[in.slot]
                                                   : "?" + num(in.slot))
                    << " " << in.argc;
                break;
            case op::call_native: {
                const native_entry* e = native_by_id(in.slot);
                out << " " << (e != nullptr ? e->name : "?" + num(in.slot))
                    << " " << in.argc;
                break;
            }
            case op::make_closure:
                out << " \""
                    << (in.fn < p.functions.size() ? p.functions[in.fn].name
                                                   : "?" + num(in.fn))
                    << "\" " << in.count;
                break;
            case op::make_function:
                out << " \""
                    << (in.fn < p.functions.size() ? p.functions[in.fn].name
                                                   : "?" + num(in.fn))
                    << "\"";
                break;
            case op::load_capture:
            case op::store_capture:
                out << " " << in.slot;
                break;
            case op::call_value:
                out << " " << in.argc;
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
// i dont remember writing this
// rip
