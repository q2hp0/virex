#include "bytecode/disassembler.h"

#include "bytecode/opcode.h"
#include "common/error.h"
#include "common/path_util.h"
#include "stdlib/native/native.h"

#include <array>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iomanip>
#include <limits>
#include <set>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

namespace virex {

namespace {

// control bytes and anything above ascii are escaped, so the output can be fed
// back into the assembler without losing a byte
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

std::string quote_text(const std::string& s) {
    return "\"" +
           escape_bytes(reinterpret_cast<const std::uint8_t*>(s.data()),
                        static_cast<std::uint32_t>(s.size())) +
           "\"";
}

std::string num(std::uint64_t v) {
    std::ostringstream s;
    s << v;
    return s.str();
}

// raw bits keep non-finite values and payload bits alive through a round trip
std::string hex_bits(std::uint64_t v) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "0x%016llx",
                  static_cast<unsigned long long>(v));
    return buf;
}

// whole numbers get a .0 suffix so the text looks like a real, even though the
// mnemonic already said so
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

double bits_to_real(std::uint64_t bits) {
    double d = 0.0;
    std::memcpy(&d, &bits, sizeof(d));
    return d;
}

// mnemonic and operands only. the full dump wraps this in offsets and labels;
// tools that compare two programs want none of that noise
void append_instruction(std::ostringstream& out, const program& p,
                        const instruction& in, bool plain,
                        const std::unordered_map<std::uint32_t, std::string>* labels) {
    auto target_ref = [&](std::uint32_t target) {
        if (labels != nullptr) {
            auto it = labels->find(target);
            if (it != labels->end()) {
                return it->second;
            }
        }
        return num(target);
    };

    double real_value = 0.0;
    bool raw_real = false;
    if (in.code == op::push_real) {
        real_value = bits_to_real(in.imm);
        raw_real = plain && !std::isfinite(real_value);
    }
    out << (raw_real ? "push_real_bits" : op_name(in.code));

    switch (in.code) {
    case op::push_int:
        out << " " << in.imm;
        break;
    case op::push_real:
        out << " " << (raw_real ? hex_bits(in.imm) : real_text(real_value));
        break;
    case op::push_string:
    case op::check_type:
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
        out << " " << target_ref(in.target);
        break;
    case op::call:
        out << " " << (in.fn < p.functions.size()
                           ? p.functions[in.fn].name
                           : "?" + num(in.fn))
            << " " << in.argc;
        break;
    case op::new_list:
        out << " " << in.count;
        break;
    case op::new_struct: {
        std::string name = in.slot < p.structs.size()
                               ? p.structs[in.slot].name
                               : "?" + num(in.slot);
        out << " " << (plain ? quote_text(name) : name) << " " << in.count;
        break;
    }
    case op::load_field:
    case op::store_field: {
        std::string name = in.slot < p.members.size()
                               ? p.members[in.slot]
                               : "?" + num(in.slot);
        out << " " << (plain ? quote_text(name) : name);
        break;
    }
    case op::call_method:
    case op::call_member: {
        std::string name = in.slot < p.members.size()
                               ? p.members[in.slot]
                               : "?" + num(in.slot);
        out << " " << (plain ? quote_text(name) : name) << " " << in.argc;
        break;
    }
    case op::call_native: {
        const native_entry* e = native_by_id(in.slot);
        std::string name = e != nullptr ? e->name : "?" + num(in.slot);
        out << " " << (plain ? quote_text(name) : name) << " " << in.argc;
        break;
    }
    case op::make_closure: {
        std::string name = in.fn < p.functions.size()
                               ? p.functions[in.fn].name
                               : "?" + num(in.fn);
        out << " " << (plain ? quote_text(name) : "\"" + name + "\"")
            << " " << in.count;
        break;
    }
    case op::make_function: {
        std::string name = in.fn < p.functions.size()
                               ? p.functions[in.fn].name
                               : "?" + num(in.fn);
        out << " " << (plain ? quote_text(name) : "\"" + name + "\"");
        break;
    }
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
}

}

std::string disassemble(const program& p, disasm_style style) {
    const bool plain = style == disasm_style::assembly;
    std::ostringstream out;

    if (plain) {
        out << ".name " << quote_text(file_basename(p.name)) << "\n";
        if (p.global_count != 0) {
            out << ".globals " << p.global_count << "\n";
        }
    } else {
        out << "; " << p.name << "\n";
        if (p.global_count != 0) {
            out << "; globals " << p.global_count << "\n";
        }
    }

    // member ids are positional and the code section embeds them, so the whole
    // table is printed first and later struct or method lines only fill slots
    if (!p.members.empty()) {
        out << "\n";
        for (const auto& member : p.members) {
            out << ".member " << quote_text(member) << "\n";
        }
    } else if (!p.structs.empty()) {
        out << "\n";
    }
    for (const auto& s : p.structs) {
        out << ".struct " << quote_text(s.name) << " " << s.fields.size();
        for (const auto& field : s.fields) {
            out << " " << quote_text(field);
        }
        out << "\n";
        for (std::size_t i = 0; i < s.fields.size(); ++i) {
            if (i >= s.field_types.size() || s.field_types[i].empty()) {
                continue;
            }
            out << ".fieldtype " << quote_text(s.name) << " " << i << " "
                << quote_text(s.field_types[i]) << "\n";
        }
    }
    // methods are printed by walking member ids, so the output order follows
    // the table instead of insertion order
    for (const auto& s : p.structs) {
        for (std::size_t i = 0; i < s.method_index.size(); ++i) {
            std::uint16_t fn = s.method_index[i];
            if (fn == std::numeric_limits<std::uint16_t>::max() ||
                i >= p.members.size()) {
                continue;
            }
            out << ".method " << quote_text(s.name) << " "
                << quote_text(p.members[i]) << " "
                << (fn < p.functions.size() ? p.functions[fn].name
                                            : "?" + num(fn))
                << "\n";
        }
    }

    // plain output replaces absolute branch targets with labels, because that
    // is the only form the assembler resolves
    std::unordered_map<std::uint32_t, std::string> labels;
    std::unordered_map<std::uint32_t, line_info> line_at;
    std::set<std::uint32_t> emitted_labels;
    if (plain) {
        for (const auto& entry : p.lines) {
            line_at.emplace(entry.offset, entry);
        }
        std::set<std::uint32_t> targets;
        for (const auto& f : p.functions) {
            std::uint32_t pc = f.entry;
            while (pc < f.end) {
                instruction in = decode(p.code.data(), p.code.size(), pc);
                if (has_target(in.code)) {
                    targets.insert(in.target);
                }
                if (in.size == 0) {
                    break;
                }
                pc += in.size;
            }
        }
        std::unordered_set<std::string> used;
        for (const auto& f : p.functions) {
            used.insert(f.name);
        }
        for (std::uint32_t target : targets) {
            std::string name = "L" + num(target);
            while (used.count(name) != 0) {
                name += "_";
            }
            used.insert(name);
            labels.emplace(target, std::move(name));
        }
    }

    auto emit_label = [&](std::uint32_t at) {
        auto it = labels.find(at);
        if (it == labels.end() || !emitted_labels.insert(at).second) {
            return;
        }
        out << it->second << ":\n";
    };

    std::int64_t current_file = -1;
    for (const auto& f : p.functions) {
        out << "\n.function " << f.name << " " << f.arity << " " << f.locals;
        // older listings stay byte for byte readable; only defaulted functions
        // need the extra field to survive an assemble/disassemble round trip
        if (f.min_arity != f.arity) {
            out << " " << f.min_arity;
        }
        if (!plain) {
            out << " ; entry " << f.entry << ", end " << f.end
                << ", max_stack " << f.max_stack;
        }
        out << "\n";

        std::uint32_t pc = f.entry;
        while (pc < f.end) {
            instruction in = decode(p.code.data(), p.code.size(), pc);
            if (plain) {
                auto line = line_at.find(pc);
                if (line != line_at.end()) {
                    if (line->second.file != current_file) {
                        const std::string* name = p.source_file(&line->second);
                        if (name != nullptr) {
                            out << ".file " << quote_text(*name) << "\n";
                        }
                        current_file = line->second.file;
                    }
                    out << ".line " << line->second.line << "\n";
                }
                emit_label(pc);
                out << "    ";
            } else {
                out << "  " << std::setw(4) << std::setfill('0') << pc << "  "
                    << std::setfill(' ') << std::left << std::setw(28)
                    << hex_bytes(p.code.data() + in.offset, in.size)
                    << std::right << "  ";
            }

            append_instruction(out, p, in, plain, plain ? &labels : nullptr);
            out << "\n";
            pc += in.size;
        }

        if (plain) {
            emit_label(f.end);
            out << ".end\n";
        }
    }
    return out.str();
}

std::string format_instruction(
    const program& p, const instruction& in,
    const std::unordered_map<std::uint32_t, std::string>* labels) {
    std::ostringstream out;
    append_instruction(out, p, in, true, labels);
    return out.str();
}

// file names and other text that goes back into assembly use the same quoting
// as string operands, so a path with a quote cannot break the round trip
std::string quote_assembly_string(const std::string& s) {
    return quote_text(s);
}

}
