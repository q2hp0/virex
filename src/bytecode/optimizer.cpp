#include "bytecode/optimizer.h"
#include "bytecode/opcode.h"

#include <algorithm>
#include <cstring>
#include <limits>
#include <unordered_set>
#include <vector>

namespace virex {

namespace {

void put_u32(std::vector<std::uint8_t>& out, std::size_t at, std::uint32_t v) {
    out[at] = static_cast<std::uint8_t>(v & 0xff);
    out[at + 1] = static_cast<std::uint8_t>((v >> 8) & 0xff);
    out[at + 2] = static_cast<std::uint8_t>((v >> 16) & 0xff);
    out[at + 3] = static_cast<std::uint8_t>((v >> 24) & 0xff);
}

void emit_push(std::vector<std::uint8_t>& out, std::int64_t n) {
    out.push_back(static_cast<std::uint8_t>(op::push_int));
    std::uint64_t bits = static_cast<std::uint64_t>(n);
    for (int i = 0; i < 8; ++i) {
        out.push_back(static_cast<std::uint8_t>((bits >> (8 * i)) & 0xff));
    }
}

int64_t wrap_add(int64_t a, int64_t b) {
    return static_cast<int64_t>(static_cast<std::uint64_t>(a) +
                                static_cast<std::uint64_t>(b));
}

int64_t wrap_sub(int64_t a, int64_t b) {
    return static_cast<int64_t>(static_cast<std::uint64_t>(a) -
                                static_cast<std::uint64_t>(b));
}

// the vm keeps ints in a tagged word, so only 63 bits survive a round trip.
// folding past that gives the optimizer a value the interpreter can never see.
int64_t wrap_int63(int64_t v) {
    const std::uint64_t mask = (static_cast<std::uint64_t>(1) << 63) - 1;
    std::uint64_t u = static_cast<std::uint64_t>(v) & mask;
    if ((u & (static_cast<std::uint64_t>(1) << 62)) != 0) {
        u |= ~mask;
    }
    return static_cast<int64_t>(u);
}

constexpr int64_t int_min_value = -(int64_t{1} << 62);

// division and modulo refuse the minimum value over minus one, because that
// result does not fit in an int64 and the machine would fault
bool fold_binary(op code, int64_t a, int64_t b, int64_t& out) {
    switch (code) {
    case op::add: out = wrap_int63(wrap_add(a, b)); return true;
    case op::sub: out = wrap_int63(wrap_sub(a, b)); return true;
    case op::mul:
        out = wrap_int63(static_cast<int64_t>(static_cast<std::uint64_t>(a) *
                                              static_cast<std::uint64_t>(b)));
        return true;
    case op::div:
        if (b == 0) return false;
        if (a == int_min_value && b == -1) return false;
        out = wrap_int63(a / b);
        return true;
    case op::mod:
        if (b == 0) return false;
        if (a == int_min_value && b == -1) return false;
        out = wrap_int63(a % b);
        return true;
    case op::band: out = wrap_int63(a & b); return true;
    case op::bor: out = wrap_int63(a | b); return true;
    case op::bxor: out = wrap_int63(a ^ b); return true;
    case op::shl:
        out = wrap_int63(static_cast<int64_t>(
            static_cast<std::uint64_t>(a) << (b & 63)));
        return true;
    case op::shr:
        out = wrap_int63(a >> (b & 63));
        return true;
    case op::eq: out = a == b ? 1 : 0; return true;
    case op::ne: out = a != b ? 1 : 0; return true;
    case op::lt: out = a < b ? 1 : 0; return true;
    case op::le: out = a <= b ? 1 : 0; return true;
    case op::gt: out = a > b ? 1 : 0; return true;
    case op::ge: out = a >= b ? 1 : 0; return true;
    default:
        return false;
    }
}

bool decodable(const std::uint8_t* code, std::size_t size, std::vector<instruction>& items) {
    std::size_t at = 0;
    try {
        while (at < size) {
            instruction in = decode(code, size, at);
            if (in.size == 0) {
                return false;
            }
            items.push_back(in);
            at += in.size;
        }
    } catch (const std::exception&) {
        return false;
    }
    return at == size;
}

bool same_function(const program& p, const instruction& a, const instruction& b) {
    const function_info* fa = p.function_at(a.offset);
    const function_info* fb = p.function_at(b.offset);
    return fa != nullptr && fa == fb;
}

bool one_pass(program& p, bool& changed) {
    changed = false;
    const std::vector<std::uint8_t>& code = p.code;
    std::vector<instruction> items;
    if (!decodable(code.data(), code.size(), items)) {
        return false;
    }
    if (items.empty()) {
        return true;
    }

    std::unordered_set<std::uint32_t> targets;
    for (const auto& in : items) {
        if (has_target(in.code)) {
            targets.insert(in.target);
        }
    }
    for (const auto& f : p.functions) {
        targets.insert(f.entry);
    }
    auto is_target = [&](std::uint32_t off) {
        return targets.count(off) != 0;
    };

    std::vector<std::uint8_t> out;
    out.reserve(code.size());
    std::vector<std::uint32_t> moved(code.size(),
                                     std::numeric_limits<std::uint32_t>::max());
    struct fixup {
        std::size_t at;
        std::uint32_t old_target;
    };
    std::vector<fixup> fixups;

    std::size_t i = 0;
    while (i < items.size()) {
        const instruction& a = items[i];

        // a jump to the instruction right after it is a no-op
        if (a.code == op::jmp && !is_target(a.offset) &&
            a.target == a.offset + a.size) {
            ++i;
            changed = true;
            continue;
        }

        // nop removal
        if (a.code == op::nop && !is_target(a.offset)) {
            ++i;
            changed = true;
            continue;
        }

        // push X; pop / dup; pop
        if (i + 1 < items.size() && same_function(p, a, items[i + 1]) &&
            !is_target(a.offset) && !is_target(items[i + 1].offset) &&
            ((a.code == op::push_int && items[i + 1].code == op::pop) ||
             (a.code == op::dup && items[i + 1].code == op::pop))) {
            i += 2;
            changed = true;
            continue;
        }

        // Removing instructions is easy. Keeping every surviving jump target valid is the part that bites.
        // push A; push B; op -> push result
        if (i + 2 < items.size() && same_function(p, a, items[i + 2]) &&
            a.code == op::push_int && items[i + 1].code == op::push_int &&
            !is_target(items[i + 1].offset) && !is_target(items[i + 2].offset)) {
            int64_t r = 0;
            if (fold_binary(items[i + 2].code, a.imm, items[i + 1].imm, r)) {
                moved[a.offset] = static_cast<std::uint32_t>(out.size());
                emit_push(out, r);
                i += 3;
                changed = true;
                continue;
            }
        }

        // push A; neg -> push -A
        if (i + 1 < items.size() && same_function(p, a, items[i + 1]) &&
            a.code == op::push_int && items[i + 1].code == op::neg &&
            a.imm != int_min_value &&
            !is_target(items[i + 1].offset)) {
            moved[a.offset] = static_cast<std::uint32_t>(out.size());
            emit_push(out, wrap_int63(wrap_sub(0, a.imm)));
            i += 2;
            changed = true;
            continue;
        }

        // push A; lnot -> push (A == 0)
        if (i + 1 < items.size() && same_function(p, a, items[i + 1]) &&
            a.code == op::push_int && items[i + 1].code == op::lnot &&
            !is_target(items[i + 1].offset)) {
            moved[a.offset] = static_cast<std::uint32_t>(out.size());
            emit_push(out, a.imm == 0 ? 1 : 0);
            i += 2;
            changed = true;
            continue;
        }

        moved[a.offset] = static_cast<std::uint32_t>(out.size());
        if (has_target(a.code)) {
            fixups.push_back({out.size(), a.target});
        }
        out.insert(out.end(), code.begin() + a.offset,
                   code.begin() + a.offset + a.size);
        ++i;
    }

    // every branch target and function entry must still land on an
    // instruction. if a pass removed one of them we drop the whole pass.
    for (const auto& f : p.functions) {
        if (moved[f.entry] == std::numeric_limits<std::uint32_t>::max()) {
            return false;
        }
        if (f.end != code.size() &&
            moved[f.end] == std::numeric_limits<std::uint32_t>::max()) {
            return false;
        }
    }
    for (const auto& f : fixups) {
        if (moved[f.old_target] == std::numeric_limits<std::uint32_t>::max()) {
            return false;
        }
    }

    for (const auto& f : fixups) {
        std::uint32_t target = moved[f.old_target];
        put_u32(out, f.at + 1, target);
    }
    if (!changed) {
        return true;
    }

    for (auto& f : p.functions) {
        f.entry = moved[f.entry];
        f.end = f.end == code.size() ? static_cast<std::uint32_t>(out.size())
                                     : moved[f.end];
    }
    if (!p.lines.empty()) {
        std::vector<line_info> shifted;
        shifted.reserve(p.lines.size());
        std::uint32_t last_line = 0;
        std::uint32_t last_file = 0;
        for (const auto& e : p.lines) {
            if (e.offset >= moved.size()) {
                continue;
            }
            std::uint32_t at = moved[e.offset];
            if (at == std::numeric_limits<std::uint32_t>::max() ||
                (e.line == last_line && e.file == last_file)) {
                continue;
            }
            shifted.push_back(line_info{at, e.line, e.file});
            last_line = e.line;
            last_file = e.file;
        }
        p.lines = std::move(shifted);
    }
    p.code = std::move(out);
    return true;
}

} // namespace

std::vector<opt_hint> find_peephole_hints(const std::uint8_t* code, std::size_t size) {
    std::vector<opt_hint> hints;
    if (code == nullptr || size == 0) {
        return hints;
    }
    std::vector<instruction> items;
    if (!decodable(code, size, items)) {
        return hints;
    }
    for (std::size_t i = 0; i < items.size(); ++i) {
        const instruction& a = items[i];
        if (i + 1 < items.size()) {
            const instruction& b = items[i + 1];
            if (a.code == op::push_int && b.code == op::pop) {
                hints.push_back({a.offset, a.size + b.size,
                                 "push then immediate pop does nothing"});
                continue;
            }
            if (a.code == op::dup && b.code == op::pop) {
                hints.push_back({a.offset, a.size + b.size,
                                 "dup then pop does nothing"});
                continue;
            }
            if (a.code == op::jmp && a.target == a.offset + a.size) {
                hints.push_back({a.offset, a.size,
                                 "jump to the next instruction"});
                continue;
            }
        }
        if (i + 2 < items.size() && a.code == op::push_int &&
            items[i + 1].code == op::push_int) {
            int64_t r = 0;
            if (fold_binary(items[i + 2].code, a.imm, items[i + 1].imm, r)) {
                hints.push_back({a.offset, a.size + items[i + 1].size +
                                             items[i + 2].size,
                                 "constant foldable expression"});
            }
        }
    }
    return hints;
}

bool optimize_code(std::uint8_t* code, std::size_t size) {
    if (code == nullptr || size < 2) {
        return false;
    }
    // without program metadata branch offsets cannot be relocated, so only
    // touch buffers that contain no branches at all.
    std::vector<instruction> items;
    if (!decodable(code, size, items)) {
        return false;
    }
    for (const auto& in : items) {
        if (has_target(in.code)) {
            return false;
        }
    }

    std::vector<std::uint8_t> out;
    out.reserve(size);
    bool changed = false;
    for (std::size_t i = 0; i < items.size(); ++i) {
        const instruction& a = items[i];
        if (i + 1 < items.size() && a.code == op::dup &&
            items[i + 1].code == op::pop) {
            ++i;
            changed = true;
            continue;
        }
        out.insert(out.end(), code + a.offset, code + a.offset + a.size);
    }
    if (changed) {
        std::memcpy(code, out.data(), out.size());
    }
    return changed;
}

bool optimize_program(program& p) {
    bool any = false;
    for (int pass = 0; pass < 8; ++pass) {
        bool changed = false;
        if (!one_pass(p, changed)) {
            break;
        }
        if (!changed) {
            break;
        }
        any = true;
    }
    return any;
}


std::size_t dead_byte_count(const std::uint8_t* code, std::size_t size) {
    if (!code || size == 0) return 0;

    std::size_t count = 0;
    for (std::ptrdiff_t off = static_cast<std::ptrdiff_t>(size) - 1; off >= 0; --off) {
        std::uint8_t opcode = code[off];
        bool is_terminator = (opcode == static_cast<std::uint8_t>(op::jmp) ||
                             opcode == static_cast<std::uint8_t>(op::ret) ||
                             opcode == static_cast<std::uint8_t>(op::halt) ||
                             opcode == static_cast<std::uint8_t>(op::throw_value));

        if (is_terminator) {
            count = static_cast<std::size_t>(size) - 1 - off;
            break;
        }
    }

    return count;
}

} // namespace virex
