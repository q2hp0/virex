#include "bytecode/verifier.h"

#include "bytecode/opcode.h"
#include "common/error.h"
#include "stdlib/native/native.h"

#include <cstdint>
#include <limits>
#include <vector>

namespace virex {

namespace {

[[noreturn]] void fail(const std::string& msg, std::size_t pc) {
    throw verify_error(msg, pc);
}

// every opcode has to answer this, and a wrong answer here hides in every later check
std::size_t pop_count(op code) {
    switch (code) {
    case op::pop:
    case op::store_local:
    case op::store_global:
    case op::print:
    case op::neg:
    case op::lnot:
    case op::len:
    case op::to_string:
    case op::to_int:
    case op::list_pop:
    case op::map_len:
    case op::map_clear:
    case op::map_keys:
    case op::map_values:
    case op::iter_keys:
    case op::iter_pairs:
    case op::str_upper:
    case op::str_lower:
    case op::str_trim:
    case op::chr:
    case op::ord:
    case op::assert_value:
    case op::to_real:
    case op::math_sqrt:
    case op::math_abs:
    case op::math_floor:
    case op::math_ceil:
    case op::math_round:
    case op::load_field:
    case op::load_capture:
    case op::new_cell:
    case op::load_cell:
        return 1;
    case op::check_type:
        return 1;
    case op::math_pow:
    case op::math_min:
    case op::math_max:
        return 2;
    case op::map_get:
    case op::map_has:
    case op::map_delete:
    case op::contains:
    case op::str_starts:
    case op::str_ends:
    case op::str_contains:
    case op::str_repeat:
        return 2;
    case op::map_set:
    case op::map_get_or:
    case op::str_replace:
        return 3;
    case op::add:
    case op::sub:
    case op::mul:
    case op::div:
    case op::mod:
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
    case op::load_index:
    case op::str_concat:
    case op::str_find:
    case op::list_push:
    case op::list_remove:
    case op::store_field:
    case op::store_capture:
    case op::store_cell:
        return 2;
    case op::store_index:
    case op::str_slice:
    case op::list_insert:
        return 3;
    default:
        return 0;
    }
}

std::size_t push_count(op code) {
    switch (code) {
    case op::push_int:
    case op::push_null:
    case op::push_string:
    case op::check_type:
    case op::load_local:
    case op::load_global:
    case op::dup:
    case op::new_list:
    case op::len:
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
    case op::iter_pairs:
    case op::contains:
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
    case op::push_real:
    case op::assert_value:
    case op::to_real:
    case op::math_sqrt:
    case op::math_pow:
    case op::math_abs:
    case op::math_min:
    case op::math_max:
    case op::math_floor:
    case op::math_ceil:
    case op::math_round:
    case op::new_struct:
    case op::load_field:
    case op::load_capture:
    case op::new_cell:
    case op::load_cell:
    case op::make_closure:
    case op::make_function:
    case op::call_value:
        return 1;
    case op::add:
    case op::sub:
    case op::mul:
    case op::div:
    case op::mod:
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
    case op::neg:
    case op::load_index:
        return 1;
    default:
        return 0;
    }
}

}

void verify(program& p, std::size_t stack_limit) {
    if (p.code.empty()) {
        fail("empty program", 0);
    }
    if (p.code.size() > (32u * 1024u * 1024u)) {
        fail("program is too large", 0);
    }
    if (p.functions.empty()) {
        fail("no functions", 0);
    }
    if (p.functions.front().arity != 0) {
        fail("entry function must take no arguments", p.functions.front().entry);
    }

    std::vector<std::uint8_t> starts(p.code.size(), 0);
    std::size_t at = 0;
    while (at < p.code.size()) {
        if (at != static_cast<std::uint32_t>(at)) {
            fail("program is too large", at);
        }
        starts[at] = 1;
        instruction in = decode(p.code.data(), p.code.size(), at);
        if (in.size == 0) {
            fail("zero sized instruction", at);
        }
        at += in.size;
    }
    if (at != p.code.size()) {
        fail("bytecode ends in the middle of an instruction", at);
    }

    for (std::size_t i = 0; i < p.functions.size(); ++i) {
        auto& f = p.functions[i];
        if (f.entry >= f.end || f.end > p.code.size()) {
            fail("bad function bounds", f.entry);
        }
        if (!starts[f.entry]) {
            fail("function entry is not an instruction", f.entry);
        }
        if (f.slots > stack_limit) {
            fail("too many locals", f.entry);
        }

        // every path into an instruction has to agree on the stack height, or the later checks are guessing
        std::vector<int> height(p.code.size(), -1);
        std::vector<std::uint32_t> work;
        height[f.entry] = 0;
        f.max_stack = 0;
        work.push_back(f.entry);

        while (!work.empty()) {
            std::uint32_t pc = work.back();
            work.pop_back();
            instruction in = decode(p.code.data(), p.code.size(), pc);
            int h = height[pc];
            if (h < 0) {
                fail("bad stack height", pc);
            }

            auto need = [&](std::size_t n) {
                if (static_cast<std::size_t>(h) < n) {
                    fail("stack underflow", pc);
                }
            };
            auto next = [&](std::uint32_t target, int nh) {
                if (target < f.entry || target >= f.end) {
                    fail("branch leaves function", pc);
                }
                if (!starts[target]) {
                    fail("branch into the middle of an instruction", pc);
                }
                if (nh < 0 ||
                    static_cast<std::size_t>(nh) > stack_limit - f.slots) {
                    fail("stack limit exceeded", pc);
                }
                if (static_cast<std::uint32_t>(nh) > f.max_stack) {
                    f.max_stack = static_cast<std::uint32_t>(nh);
                }
                if (height[target] == -1) {
                    height[target] = nh;
                    work.push_back(target);
                } else if (height[target] != nh) {
                    fail("stack height mismatch at merge", target);
                }
            };

            switch (in.code) {
            case op::jmp:
                next(in.target, h);
                continue;
            case op::try_begin:
                // the catch label runs with the exception pushed, the normal
                // path continues with the stack unchanged
                next(in.target, h + 1);
                if (pc + in.size >= f.end) {
                    fail("try falls off function", pc);
                }
                next(pc + in.size, h);
                continue;
            case op::throw_value:
                need(1);
                continue;
            case op::jz:
            case op::jnz:
                need(1);
                next(in.target, h - 1);
                if (pc + in.size >= f.end) {
                    fail("conditional branch falls off function", pc);
                }
                next(pc + in.size, h - 1);
                continue;
            case op::call: {
                if (in.fn >= p.functions.size()) {
                    fail("call to missing function", pc);
                }
                if (in.argc < p.functions[in.fn].min_arity ||
                    in.argc > p.functions[in.fn].arity) {
                    fail("argument count mismatch", pc);
                }
                need(in.argc);
                int nh = h - static_cast<int>(in.argc) + 1;
                if (pc + in.size >= f.end) {
                    fail("call falls off function", pc);
                }
                next(pc + in.size, nh);
                continue;
            }
            case op::call_method: {
                if (in.slot >= p.members.size()) {
                    fail("call to missing method name", pc);
                }
                if (in.argc == std::numeric_limits<std::uint16_t>::max()) {
                    fail("argument count overflow", pc);
                }
                need(static_cast<std::size_t>(in.argc) + 1);
                int nh = h - static_cast<int>(in.argc);
                if (pc + in.size >= f.end) {
                    fail("method call falls off function", pc);
                }
                next(pc + in.size, nh);
                continue;
            }
            case op::call_member: {
                if (in.slot >= p.members.size()) {
                    fail("call to missing member name", pc);
                }
                if (in.argc == std::numeric_limits<std::uint16_t>::max()) {
                    fail("argument count overflow", pc);
                }
                need(static_cast<std::size_t>(in.argc) + 1);
                int nh = h - static_cast<int>(in.argc);
                if (pc + in.size >= f.end) {
                    fail("member call falls off function", pc);
                }
                next(pc + in.size, nh);
                continue;
            }
            case op::call_native: {
                const native_entry* e = native_by_id(in.slot);
                if (e == nullptr) {
                    fail("call to missing native", pc);
                }
                if (!native_accepts(*e, in.argc)) {
                    fail("native argument count mismatch", pc);
                }
                need(in.argc);
                int nh = h - static_cast<int>(in.argc) + 1;
                if (pc + in.size >= f.end) {
                    fail("native call falls off function", pc);
                }
                next(pc + in.size, nh);
                continue;
            }
            case op::make_closure: {
                if (in.fn >= p.functions.size()) {
                    fail("closure body is missing", pc);
                }
                need(in.count);
                int nh = h - static_cast<int>(in.count) + 1;
                if (pc + in.size >= f.end) {
                    fail("make_closure falls off function", pc);
                }
                next(pc + in.size, nh);
                continue;
            }
            case op::make_function: {
                if (in.fn >= p.functions.size()) {
                    fail("function value is missing", pc);
                }
                if (pc + in.size >= f.end) {
                    fail("make_function falls off function", pc);
                }
                next(pc + in.size, h + 1);
                continue;
            }
            case op::call_value: {
                if (in.argc == std::numeric_limits<std::uint16_t>::max()) {
                    fail("argument count overflow", pc);
                }
                need(static_cast<std::size_t>(in.argc) + 1);
                int nh = h - static_cast<int>(in.argc);
                if (pc + in.size >= f.end) {
                    fail("call_value falls off function", pc);
                }
                next(pc + in.size, nh);
                continue;
            }
            case op::new_struct: {
                if (in.slot >= p.structs.size()) {
                    fail("new_struct with missing type", pc);
                }
                if (p.structs[in.slot].fields.size() != in.count) {
                    fail("field count mismatch", pc);
                }
                need(in.count);
                int nh = h - static_cast<int>(in.count) + 1;
                if (pc + in.size >= f.end) {
                    fail("new_struct falls off function", pc);
                }
                next(pc + in.size, nh);
                continue;
            }
            case op::ret:
                need(1);
                continue;
            case op::halt:
                continue;
            default:
                break;
            }

            need(pop_count(in.code));
            if (in.code == op::dup) {
                need(1);
            }
            if (in.code == op::swap) {
                need(2);
            }
            if (in.code == op::load_local || in.code == op::store_local) {
                if (in.slot >= f.slots) {
                    fail("local out of range", pc);
                }
            }
            if (in.code == op::load_global || in.code == op::store_global) {
                if (in.slot >= p.global_count) {
                    fail("global out of range", pc);
                }
            }
            if (in.code == op::new_list) {
                need(in.count);
            }
            if (in.code == op::load_field || in.code == op::store_field) {
                if (in.slot >= p.members.size()) {
                    fail("missing field name", pc);
                }
            }

            int nh = h - static_cast<int>(pop_count(in.code)) +
                     static_cast<int>(push_count(in.code));
            if (in.code == op::new_list) {
                nh = h - static_cast<int>(in.count) + 1;
            }
            if (in.code == op::swap) {
                nh = h;
            }
            if (in.code == op::nop) {
                nh = h;
            }

            // underflow and overflow are not runtime features; reject the mess here
            if (nh < 0 ||
                static_cast<std::size_t>(nh) > stack_limit - f.slots) {
                fail("stack limit exceeded", pc);
            }
            if (static_cast<std::uint32_t>(nh) > f.max_stack) {
                f.max_stack = static_cast<std::uint32_t>(nh);
            }

            std::uint32_t after = pc + in.size;
            if (after >= f.end) {
                fail("function falls off the end", pc);
            }
            next(after, nh);
        }
    }
}

}
