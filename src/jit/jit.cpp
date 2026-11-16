#include "jit/jit.h"

#include "bytecode/opcode.h"
#include "common/value.h"
#include "jit/x64_emitter.h"
#include "memory/exec_mem.h"

#include <algorithm>
#include <cstddef>
#include <stdexcept>

namespace virex {

namespace {

void emit_epilogue(x64_emitter& e) {
    // save vm stack pointer back into the state
    e.mov_reg_reg(reg::rcx, reg::r12);
    e.mov_reg_mem(reg::rax, reg::r14, 0);
    e.sub_reg_reg(reg::rcx, reg::rax);
    // the register holds a byte address, so it is divided by eight here just to
    // be stored back into the state as a slot index
    e.shr_imm(reg::rcx, 3);
    e.mov_mem_reg(reg::r14, 8, reg::rcx);

    e.mov_reg32_reg32(reg::rax, reg::r15);
    e.pop_reg(reg::r12);
    e.pop_reg(reg::r13);
    e.pop_reg(reg::r14);
    e.pop_reg(reg::r15);
    e.ret();
}

void push_rax(x64_emitter& e) {
    e.mov_mem_reg(reg::r12, 0, reg::rax);
    e.add_imm32(reg::r12, 8);
}

void emit_signal(x64_emitter& e, jit_signal s) {
    // the signal field is four bytes wide. an eight byte store here would
    // overwrite the call fields that sit right after it
    e.mov_imm32(reg::rax, static_cast<std::uint32_t>(s));
    e.mov_mem_reg32(reg::r14,
                    static_cast<std::int32_t>(offsetof(jit_state, signal)),
                    reg::rax);
}

void pop_to(x64_emitter& e, reg r) {
    e.sub_imm32(reg::r12, 8);
    e.mov_reg_mem(r, reg::r12, 0);
}

// try to turn one basic block into machine code. not every opcode is invited.
// unsupported work can stay with the interpreter instead of pretending this emitter knows everything.
//
// i refuse to believe a bytecode-to-x86 translator needs this much ceremony.
// half the function is checking whether it is allowed to do the other half,
// and the other half is rearranging registers so the first half can pretend
// it did not. the bail path alone carries more state than some whole
// interpreters. this is not engineering, it is a group project between a
// stack pointer and an instruction set that never learned to share.
bool build_block(const program& p, std::uint32_t start, std::uint32_t end,
                 std::vector<std::uint8_t>& out) {
    if (start >= end) {
        return false;
    }

    x64_emitter e;
    e.push_reg(reg::r15);
    e.push_reg(reg::r14);
    e.push_reg(reg::r13);
    e.push_reg(reg::r12);

    // r14 = state, r12 = next stack slot, r13 = frame base
    e.mov_reg_reg(reg::r14, reg::rdi);
    e.mov_reg_mem(reg::r12, reg::r14, 0);
    e.mov_reg_mem(reg::rax, reg::r14, 8);
    e.lea(reg::r12, reg::r12, reg::rax, 3, 0);
    e.mov_reg_mem(reg::r13, reg::r14, 0);
    e.mov_reg_mem(reg::rax, reg::r14, 16);
    e.lea(reg::r13, reg::r13, reg::rax, 3, 0);

    // r11 holds the tag mask for the integer checks below
    e.mov_imm32(reg::r11, 1);
    // r10 points at the globals array, used by load_global/store_global
    e.mov_reg_mem(reg::r10, reg::r14, 24);
    std::size_t bail = e.new_label();

    auto guard_binary_ints = [&](std::uint32_t at) {
        // if either stack operand is not a plain int, let the interpreter
        // re-run this instruction so it can raise the right error
        e.mov_imm32(reg::r15, at);
        e.mov_reg_mem(reg::rax, reg::r12, -8);
        e.test_reg_reg(reg::rax, reg::r11);
        e.jcc_label(cc::ne, bail);
        e.mov_reg_mem(reg::rax, reg::r12, -16);
        e.test_reg_reg(reg::rax, reg::r11);
        e.jcc_label(cc::ne, bail);
    };

    auto guard_top_int = [&](std::uint32_t at) {
        // real and null values carry the low tag bit, so they bail out
        e.mov_imm32(reg::r15, at);
        e.mov_reg_mem(reg::rax, reg::r12, -8);
        e.test_reg_reg(reg::rax, reg::r11);
        e.jcc_label(cc::ne, bail);
    };

    std::uint32_t pc = start;
    bool stop = false;
    while (pc < end) {
        instruction in = decode(p.code.data(), p.code.size(), pc);
        if (pc + in.size > end) {
            return false;
        }

        // a branch only compiles when it sits last in the block, so every path
        // reaches the same epilogue instead of exiting from the middle
        if (is_branch(in.code)) {
            if (pc + in.size != end) {
                return false;
            }
            if (in.code == op::jmp) {
                e.mov_imm32(reg::r15, in.target);
            } else {
                guard_top_int(pc);
                pop_to(e, reg::rax);
                e.test_reg_reg(reg::rax, reg::rax);
                e.mov_imm32(reg::r15, pc + in.size);
                e.mov_imm32(reg::rcx, in.target);
                e.cmovcc(in.code == op::jz ? cc::eq : cc::ne, reg::r15, reg::rcx);
            }
            emit_epilogue(e);
            e.bind(bail);
            emit_signal(e, jit_signal::bail);
            emit_epilogue(e);
            out = e.finish();
            return true;
        }

        switch (in.code) {
        case op::jmp:
        case op::jz:
        case op::jnz:
            return false;
        case op::nop:
            break;
        case op::push_int:
            e.mov_imm64(reg::rax, make_int(in.imm));
            push_rax(e);
            break;
        case op::push_null:
            e.mov_imm32(reg::rax, 1);
            push_rax(e);
            break;
        case op::pop:
            e.sub_imm32(reg::r12, 8);
            break;
        case op::dup:
            e.mov_reg_mem(reg::rax, reg::r12, -8);
            push_rax(e);
            break;
        case op::swap:
            e.mov_reg_mem(reg::rax, reg::r12, -8);
            e.mov_reg_mem(reg::rcx, reg::r12, -16);
            e.mov_mem_reg(reg::r12, -8, reg::rcx);
            e.mov_mem_reg(reg::r12, -16, reg::rax);
            break;
        case op::load_local:
            e.mov_reg_mem(reg::rax, reg::r13, static_cast<std::int32_t>(in.slot) * 8);
            push_rax(e);
            break;
        case op::store_local:
            pop_to(e, reg::rax);
            e.mov_mem_reg(reg::r13, static_cast<std::int32_t>(in.slot) * 8, reg::rax);
            break;
        case op::add:
            guard_binary_ints(pc);
            pop_to(e, reg::rcx);
            pop_to(e, reg::rax);
            e.add_reg_reg(reg::rax, reg::rcx);
            push_rax(e);
            break;
        case op::sub:
            guard_binary_ints(pc);
            pop_to(e, reg::rcx);
            pop_to(e, reg::rax);
            e.sub_reg_reg(reg::rax, reg::rcx);
            push_rax(e);
            break;
        case op::mul:
            guard_binary_ints(pc);
            pop_to(e, reg::rcx);
            pop_to(e, reg::rax);
            // both operands lose the tag bit, multiply as plain integers, and get
            // one back, which reproduces the interpreter's wrap on overflow
            e.sar_imm(reg::rax, 1);
            e.sar_imm(reg::rcx, 1);
            e.imul_reg_reg(reg::rax, reg::rcx);
            e.shl_imm(reg::rax, 1);
            push_rax(e);
            break;
        case op::neg:
            guard_top_int(pc);
            pop_to(e, reg::rax);
            e.neg_reg(reg::rax);
            push_rax(e);
            break;
        case op::band:
        case op::bor:
        case op::bxor:
            guard_binary_ints(pc);
            pop_to(e, reg::rcx);
            pop_to(e, reg::rax);
            if (in.code == op::band) e.and_reg_reg(reg::rax, reg::rcx);
            if (in.code == op::bor) e.or_reg_reg(reg::rax, reg::rcx);
            if (in.code == op::bxor) e.xor_reg_reg(reg::rax, reg::rcx);
            push_rax(e);
            break;
        case op::shl:
        case op::shr:
            guard_binary_ints(pc);
            pop_to(e, reg::rcx);
            pop_to(e, reg::rax);
            e.sar_imm(reg::rax, 1);
            e.sar_imm(reg::rcx, 1);
            // x86 already masks a variable shift count to six bits, but the and
            // is explicit so counts above sixty three match the interpreter
            e.and_imm32(reg::rcx, 63);
            if (in.code == op::shl) e.shl_cl(reg::rax);
            if (in.code == op::shr) e.sar_cl(reg::rax);
            e.shl_imm(reg::rax, 1);
            push_rax(e);
            break;
        case op::div:
        case op::mod: {
            guard_binary_ints(pc);
            // keep the operands on the vm stack until all checks pass, a bail
            // here must leave sp untouched so the interpreter can re-run it
            e.mov_reg_mem(reg::rcx, reg::r12, -8);
            e.mov_reg_mem(reg::rax, reg::r12, -16);
            e.sar_imm(reg::rax, 1);
            e.sar_imm(reg::rcx, 1);

            // divide by zero goes back to the interpreter, it raises the error
            std::size_t nonzero = e.new_label();
            e.test_reg_reg(reg::rcx, reg::rcx);
            e.jcc_label(cc::ne, nonzero);
            e.mov_imm32(reg::r15, pc);
            e.jmp_label(bail);
            e.bind(nonzero);

            // -2^62 / -1 would trap the cpu, treat it like the interpreter
            // and bail out before idiv
            std::size_t normal = e.new_label();
            e.mov_imm64(reg::rdx, 0xC000000000000000ull);
            e.cmp_reg_reg(reg::rax, reg::rdx);
            e.jcc_label(cc::ne, normal);
            e.mov_imm64(reg::rdx, 0xFFFFFFFFFFFFFFFFull);
            e.cmp_reg_reg(reg::rcx, reg::rdx);
            e.jcc_label(cc::ne, normal);
            e.mov_imm32(reg::r15, pc);
            e.jmp_label(bail);
            e.bind(normal);

            // cqo sign extends rax into rdx before the divide, since the hardware
            // demands a double width dividend it is about to ignore
            e.cqo();
            e.idiv_reg(reg::rcx);
            if (in.code == op::mod) {
                e.mov_reg_reg(reg::rax, reg::rdx);
            }
            e.shl_imm(reg::rax, 1);
            e.sub_imm32(reg::r12, 16);
            push_rax(e);
            break;
        }
        case op::load_global:
            // the globals base sits in r10 for the whole block, so an array that
            // reallocates inside a call would leave this pointer stale
            e.mov_reg_mem(reg::rax, reg::r10,
                          static_cast<std::int32_t>(in.slot) * 8);
            push_rax(e);
            break;
        case op::store_global:
            pop_to(e, reg::rax);
            e.mov_mem_reg(reg::r10, static_cast<std::int32_t>(in.slot) * 8, reg::rax);
            break;
        case op::assert_value:
            e.mov_imm32(reg::r15, pc);
            e.mov_reg_mem(reg::rax, reg::r12, -8);
            e.test_reg_reg(reg::rax, reg::r11);
            e.jcc_label(cc::ne, bail);
            {
                std::size_t ok = e.new_label();
                e.test_reg_reg(reg::rax, reg::rax);
                e.jcc_label(cc::ne, ok);
                e.jmp_label(bail);
                e.bind(ok);
            }
            break;
        case op::eq:
        case op::ne:
        case op::lt:
        case op::le:
        case op::gt:
        case op::ge: {
            {
                // comparisons only compile for ints; objects and null go back
                // to the interpreter so structural string compare stays correct
                e.mov_imm32(reg::r15, pc);
                e.mov_reg_mem(reg::rax, reg::r12, -8);
                e.test_reg_reg(reg::rax, reg::r11);
                e.jcc_label(cc::ne, bail);
                e.mov_reg_mem(reg::rax, reg::r12, -16);
                e.test_reg_reg(reg::rax, reg::r11);
                e.jcc_label(cc::ne, bail);
            }
            pop_to(e, reg::rcx);
            pop_to(e, reg::rax);
            e.cmp_reg_reg(reg::rax, reg::rcx);
            cc cond = cc::eq;
            if (in.code == op::ne) cond = cc::ne;
            if (in.code == op::lt) cond = cc::lt;
            if (in.code == op::le) cond = cc::le;
            if (in.code == op::gt) cond = cc::gt;
            if (in.code == op::ge) cond = cc::ge;
            e.setcc(cond, reg::rax);
            e.movzx_r32_r8(reg::rax, reg::rax);
            e.shl_imm(reg::rax, 1);
            push_rax(e);
            break;
        }
        case op::lnot:
            guard_top_int(pc);
            pop_to(e, reg::rax);
            e.test_reg_reg(reg::rax, reg::rax);
            e.setcc(cc::eq, reg::rax);
            e.movzx_r32_r8(reg::rax, reg::rax);
            e.shl_imm(reg::rax, 1);
            push_rax(e);
            break;
        case op::call:
            if (pc + in.size != end) {
                return false;
            }
            // the frame stack belongs to the interpreter, so keep the arguments
            // on the vm stack and let it build the callee frame after this block exits
            e.mov_imm32(reg::rax, in.fn);
            e.mov_mem_reg32(reg::r14,
                            static_cast<std::int32_t>(offsetof(jit_state, call_fn)),
                            reg::rax);
            e.mov_imm32(reg::rax, in.argc);
            e.mov_mem_reg32(reg::r14,
                            static_cast<std::int32_t>(offsetof(jit_state, call_argc)),
                            reg::rax);
            e.mov_imm32(reg::rax, pc + in.size);
            e.mov_mem_reg32(reg::r14,
                            static_cast<std::int32_t>(offsetof(jit_state, call_ret)),
                            reg::rax);
            emit_signal(e, jit_signal::call);
            break;
        case op::ret:
            if (pc + in.size != end) {
                return false;
            }
            // the return value stays on the stack; the interpreter pops it and
            // restores the caller frame in one step
            emit_signal(e, jit_signal::return_value);
            break;
        case op::halt:
        case op::push_string:
        case op::new_list:
        case op::load_index:
        case op::store_index:
        case op::len:
        case op::print:
        case op::gc:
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
        case op::to_real:
        case op::math_sqrt:
        case op::math_pow:
        case op::math_abs:
        case op::math_min:
        case op::math_max:
        case op::math_floor:
        case op::math_ceil:
        case op::math_round:
            stop = true;
            break;
        // These instructions need runtime services this emitter does not reproduce. Saying no here is the safe path.
        // exception handling needs vm state this block does not own.
        // bail out and let the interpreter deal with the actual mess.
        case op::throw_value:
        case op::try_begin:
        case op::try_end:
        case op::new_struct:
        case op::load_field:
        case op::store_field:
        case op::call_method:
        case op::call_member:
        case op::call_native:
        case op::make_closure:
        case op::make_function:
        case op::load_capture:
        case op::store_capture:
        case op::call_value:
        case op::new_cell:
        case op::load_cell:
        case op::store_cell:
        case op::check_type:
            stop = true;
            break;
        }
        if (stop) {
            break;
        }
        pc += in.size;
    }

    if (stop) {
        // the prefix is still worth keeping. stop at the first instruction
        // this emitter cannot reproduce and let the interpreter run just that
        // one, rather than throwing away the whole block
        if (pc == start) {
            return false;
        }
        e.mov_imm32(reg::r15, pc);
        e.jmp_label(bail);
        e.bind(bail);
        emit_signal(e, jit_signal::bail);
        emit_epilogue(e);
        out = e.finish();
        return true;
    }

    e.mov_imm32(reg::r15, end);
    emit_epilogue(e);
    e.bind(bail);
    emit_signal(e, jit_signal::bail);
    emit_epilogue(e);
    out = e.finish();
    return true;
}

}

jit_engine::jit_engine(const program& p, std::size_t block_count)
    : program_(p) {
    pages_.resize(block_count);
    entries_.assign(block_count, nullptr);
}

jit_engine::~jit_engine() = default;

bool jit_engine::compile(std::size_t id, std::uint32_t start, std::uint32_t end) {
    if (id >= entries_.size()) {
        return false;
    }
    if (entries_[id] != nullptr) {
        return true;
    }

    std::vector<std::uint8_t> code;
    if (!build_block(program_, start, end, code)) {
        return false;
    }

    // each block gets its own mapping even when it holds twenty bytes of code, so
    // a program with many tiny blocks spends whole pages on almost nothing
    // The bytes are ready; the page still has to lose write permission before it gets to execute. Security has standards.
    auto mem = std::make_unique<exec_mem>(code.size());
    std::copy(code.begin(), code.end(), mem->data());
    // bytes are written. now the page loses write permission before it gets to execute.
    // writable and executable at the same time is a shortcut we are not taking.
    mem->seal();

    entries_[id] = mem->entry<block_fn>();
    pages_[id] = std::move(mem);
    ++compiled_;
    return true;
}

std::uint32_t jit_engine::run(std::size_t id, jit_state* state) {
    if (id >= entries_.size() || entries_[id] == nullptr) {
        throw std::runtime_error("jit block was not compiled");
    }
    ++executions_;
    return entries_[id](state);
}

bool jit_engine::has_code(std::size_t id) const {
    return id < entries_.size() && entries_[id] != nullptr;
}

}
