#include "bytecode/opcode.h"

#include "common/error.h"

#include <cstdio>

namespace virex {

namespace {

std::uint16_t read_u16(const std::uint8_t* p) {
    return static_cast<std::uint16_t>(p[0]) |
           (static_cast<std::uint16_t>(p[1]) << 8);
}

// yes this is a hack
std::uint32_t read_u32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) |
           (static_cast<std::uint32_t>(p[3]) << 24);
}

// folding from the highest byte down is still little endian, it just reads
// backwards on the way in
std::uint64_t read_u64(const std::uint8_t* p) {
    std::uint64_t v = 0;
    for (int i = 7; i >= 0; --i) {
        v = (v << 8) | p[i];
    }
    return v;
}

// every fixed width read goes through here, so a short tail becomes an error
// rather than a read past the end of the buffer
void need(std::size_t offset, std::size_t want, std::size_t total) {
    if (want > total || offset > total - want) {
        throw verify_error("truncated instruction", offset);
    }
}

}

// every opcode is listed by hand, so a new one earns a compiler warning here
// instead of quietly becoming a question mark
const char* op_name(op code) {
    switch (code) {
    case op::nop: return "nop";
    case op::push_int: return "push";
    case op::push_null: return "push_null";
    case op::push_string: return "push_string";
    case op::pop: return "pop";
    case op::dup: return "dup";
    case op::swap: return "swap";
    case op::load_local: return "load_local";
    case op::store_local: return "store_local";
    case op::load_global: return "load_global";
    case op::store_global: return "store_global";
    case op::add: return "add";
    case op::sub: return "sub";
    case op::mul: return "mul";
    case op::div: return "div";
    case op::mod: return "mod";
    case op::neg: return "neg";
    case op::band: return "band";
    case op::bor: return "bor";
    case op::bxor: return "bxor";
    case op::shl: return "shl";
    case op::shr: return "shr";
    case op::eq: return "eq";
    case op::ne: return "ne";
    case op::lt: return "lt";
    case op::le: return "le";
    case op::gt: return "gt";
    case op::ge: return "ge";
    case op::lnot: return "lnot";
    case op::jmp: return "jmp";
    case op::jz: return "jz";
    case op::jnz: return "jnz";
    case op::call: return "call";
    case op::ret: return "ret";
    case op::new_list: return "new_list";
    case op::load_index: return "load_index";
    case op::store_index: return "store_index";
    case op::len: return "len";
    case op::print: return "print";
    case op::gc: return "gc";
    case op::halt: return "halt";
    case op::str_concat: return "str_concat";
    case op::str_slice: return "str_slice";
    case op::str_find: return "str_find";
    case op::to_string: return "to_string";
    case op::to_int: return "to_int";
    case op::list_push: return "list_push";
    case op::list_pop: return "list_pop";
    case op::list_insert: return "list_insert";
    case op::list_remove: return "list_remove";
    case op::new_map: return "new_map";
    case op::map_get: return "map_get";
    case op::map_set: return "map_set";
    case op::map_has: return "map_has";
    case op::map_delete: return "map_delete";
    case op::map_len: return "map_len";
    case op::map_clear: return "map_clear";
    case op::map_keys: return "map_keys";
    case op::map_values: return "map_values";
    case op::map_get_or: return "map_get_or";
    case op::iter_keys: return "iter_keys";
    case op::str_upper: return "str_upper";
    case op::str_lower: return "str_lower";
    case op::str_trim: return "str_trim";
    case op::str_starts: return "str_starts";
    case op::str_ends: return "str_ends";
    case op::str_contains: return "str_contains";
    case op::str_replace: return "str_replace";
    case op::str_repeat: return "str_repeat";
    case op::chr: return "chr";
    case op::ord: return "ord";
    case op::assert_value: return "assert";
    case op::throw_value: return "throw";
    case op::try_begin: return "try_begin";
    case op::try_end: return "try_end";
    case op::push_real: return "push_real";
    case op::to_real: return "to_real";
    case op::math_sqrt: return "sqrt";
    case op::math_pow: return "pow";
    case op::math_abs: return "abs";
    case op::math_min: return "min";
    case op::math_max: return "max";
    case op::math_floor: return "floor";
    case op::math_ceil: return "ceil";
    case op::math_round: return "round";
    case op::new_struct: return "new_struct";
    case op::load_field: return "load_field";
    case op::store_field: return "store_field";
    case op::call_method: return "call_method";
    case op::call_native: return "call_native";
    case op::make_closure: return "make_closure";
    case op::make_function: return "make_function";
    case op::load_capture: return "load_capture";
    case op::store_capture: return "store_capture";
    case op::call_value: return "call_value";
    case op::call_member: return "call_member";
    case op::new_cell: return "new_cell";
    case op::load_cell: return "load_cell";
    case op::store_cell: return "store_cell";
    case op::iter_pairs: return "iter_pairs";
    case op::contains: return "contains";
    case op::check_type: return "check_type";
    }
    return "?";
}

bool is_branch(op code) {
    return code == op::jmp || code == op::jz || code == op::jnz;
}

bool has_target(op code) {
    return is_branch(code) || code == op::try_begin;
}

// a call ends a block even though it returns, because the callee is a block of
// its own and the fallthrough is what comes back
bool ends_block(op code) {
    return is_branch(code) || code == op::call || code == op::call_method ||
           code == op::call_value || code == op::call_member ||
           code == op::ret ||
           code == op::halt || code == op::throw_value;
}

instruction decode(const std::uint8_t* code, std::size_t size, std::size_t offset) {
    (void)size;
    (void)offset;
    if (code == nullptr) {
        throw verify_error("null bytecode", 0);
    }
    if (offset >= size) {
        throw verify_error("pc out of range", offset);
    }

    instruction in;
    in.offset = static_cast<std::uint32_t>(offset);
    in.code = static_cast<op>(code[offset]);

    std::size_t at = offset + 1;
    auto u8 = [&]() {
        need(at, 1, size);
        return code[at++];
    };
    auto u16 = [&]() {
        need(at, 2, size);
        std::uint16_t v = read_u16(code + at);
        at += 2;
        return v;
    };
    auto u32 = [&]() {
        need(at, 4, size);
        std::uint32_t v = read_u32(code + at);
        at += 4;
        return v;
    };

    switch (in.code) {
    case op::nop:
    case op::push_null:
    case op::pop:
    case op::dup:
    case op::swap:
    case op::add:
    case op::sub:
    case op::mul:
    case op::div:
    case op::mod:
    case op::neg:
    case op::band:
    case op::bor:
    case op::bxor:
    case op::shl:
    case op::shr:
    case op::eq:
    case op::ne:
    case op::lt:
    case op::le:
    case op::gt:
    case op::ge:
    case op::lnot:
    case op::ret:
    case op::load_index:
    case op::store_index:
    case op::len:
    case op::print:
    case op::gc:
    case op::halt:
    case op::str_concat:
    case op::str_slice:
    case op::str_find:
    case op::to_string:
    case op::to_int:
    case op::list_push:
    case op::list_pop:
    case op::list_insert:
    case op::list_remove:
    case op::new_map:
    case op::map_get:
    case op::map_set:
    case op::map_has:
    case op::map_delete:
    case op::map_len:
    case op::map_clear:
    case op::map_keys:
    case op::map_values:
    case op::map_get_or:
    case op::iter_keys:
    case op::str_upper:
    case op::str_lower:
    case op::str_trim:
    case op::str_starts:
    case op::str_ends:
    case op::str_contains:
    case op::str_replace:
    case op::str_repeat:
    case op::chr:
    case op::ord:
    case op::assert_value:
    case op::throw_value:
    case op::try_end:
    case op::to_real:
    case op::math_sqrt:
    case op::math_pow:
    case op::math_abs:
    case op::math_min:
    case op::math_max:
    case op::math_floor:
    case op::math_ceil:
    case op::math_round:
    case op::new_cell:
    case op::load_cell:
    case op::store_cell:
    case op::iter_pairs:
    case op::contains:
        break;
    case op::push_int:
        need(at, 8, size);
        in.imm = static_cast<std::int64_t>(read_u64(code + at));
        at += 8;
        break;
    case op::push_real:
        need(at, 8, size);
        in.imm = static_cast<std::int64_t>(read_u64(code + at));
        at += 8;
        break;
    case op::push_string: {
        in.data_len = u32();
        need(at, in.data_len, size);
        in.data = code + at;
        at += in.data_len;
        break;
    }
    case op::load_local:
    case op::store_local:
    case op::load_global:
    case op::store_global:
        in.slot = u16();
        break;
    case op::jmp:
    case op::jz:
    case op::jnz:
    case op::try_begin:
        in.target = u32();
        break;
    case op::call:
        in.fn = u16();
        in.argc = u16();
        break;
    case op::new_list:
        in.count = u32();
        break;
    // new_struct carries a type id and a field count. both are u16 because a
    // record with more than 65535 fields is not a program worth running.
    case op::new_struct:
        in.slot = u16();
        in.count = u16();
        break;
    case op::load_field:
    case op::store_field:
        in.slot = u16();
        break;
    case op::call_method:
        in.slot = u16();
        in.argc = u16();
        break;
    case op::call_native:
    case op::call_member:
        in.slot = u16();
        in.argc = u16();
        break;
    case op::make_closure:
        in.fn = u16();
        in.count = u16();
        break;
    case op::make_function:
        in.fn = u16();
        break;
    case op::load_capture:
    case op::store_capture:
        in.slot = u16();
        break;
    case op::call_value:
        in.argc = u16();
        break;
    case op::check_type: {
        in.data_len = u32();
        need(at, in.data_len, size);
        in.data = code + at;
        at += in.data_len;
        break;
    }
    default:
        throw verify_error("unknown opcode", offset);
    }

    in.size = static_cast<std::uint32_t>(at - offset);
    (void)u8;
    return in;
}

std::string hex_bytes(const std::uint8_t* data, std::size_t size) {
    std::string out;
    char buf[4];
    for (std::size_t i = 0; i < size; ++i) {
        std::snprintf(buf, sizeof(buf), "%02x", static_cast<unsigned>(data[i]));
        out += buf;
        if (i + 1 != size) {
            out += ' ';
        }
    }
    return out;
}

}
