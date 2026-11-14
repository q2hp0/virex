#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace virex {

enum class reg : std::uint8_t {
    rax = 0, rcx = 1, rdx = 2, rbx = 3,
    rsp = 4, rbp = 5, rsi = 6, rdi = 7,
    r8 = 8, r9 = 9, r10 = 10, r11 = 11,
    r12 = 12, r13 = 13, r14 = 14, r15 = 15,
};

enum class cc : std::uint8_t {
    eq = 4,
    ne = 5,
    lt = 12,
    le = 14,
    gt = 15,
    ge = 13,
};

class x64_emitter {
public:
    std::size_t position() const { return code_.size(); }

    void emit_u8(std::uint8_t v);
    void emit_u32(std::uint32_t v);
    void emit_u64(std::uint64_t v);

    void mov_imm64(reg dst, std::uint64_t v);
    void mov_imm32(reg dst, std::uint32_t v);
    void mov_reg_reg(reg dst, reg src);
    void mov_reg32_reg32(reg dst, reg src);
    void mov_reg_mem(reg dst, reg base, std::int32_t disp);
    void mov_mem_reg(reg base, std::int32_t disp, reg src);
    void mov_mem_reg32(reg base, std::int32_t disp, reg src);
    void lea(reg dst, reg base, reg index, std::uint8_t scale, std::int32_t disp);

    void add_reg_reg(reg dst, reg src);
    void sub_reg_reg(reg dst, reg src);
    void and_reg_reg(reg dst, reg src);
    void or_reg_reg(reg dst, reg src);
    void xor_reg_reg(reg dst, reg src);
    void add_imm32(reg dst, std::int32_t v);
    void sub_imm32(reg dst, std::int32_t v);
    void and_imm32(reg dst, std::int32_t v);
    void imul_reg_reg(reg dst, reg src);
    void neg_reg(reg r);
    void sar_imm(reg r, std::uint8_t bits);
    void shr_imm(reg r, std::uint8_t bits);
    void shl_imm(reg r, std::uint8_t bits);
    void sar_cl(reg r);
    void shr_cl(reg r);
    void shl_cl(reg r);
    void test_reg_reg(reg a, reg b);
    void cmp_reg_reg(reg a, reg b);

    void setcc(cc cond, reg dst);
    void movzx_r32_r8(reg dst, reg src);
    void cmovcc(cc cond, reg dst, reg src);

    void push_reg(reg r);
    void pop_reg(reg r);
    void ret();

    void cqo();
    void idiv_reg(reg r);

    std::size_t new_label();
    void bind(std::size_t label);
    void jmp_label(std::size_t label);
    void jcc_label(cc cond, std::size_t label);

    const std::vector<std::uint8_t>& bytes() const { return code_; }
    std::vector<std::uint8_t> finish();

private:
    struct fixup {
        std::size_t at;
        std::size_t label;
    };

    void rex(bool w, reg r, reg x, reg b);
    void modrm(std::uint8_t mod, std::uint8_t r, std::uint8_t rm);
    void sib(std::uint8_t scale, std::uint8_t index, std::uint8_t base);
    void mem_modrm(reg r, reg base, std::int32_t disp);
    void patch();

    std::vector<std::uint8_t> code_;
    std::vector<std::size_t> labels_;
    std::vector<fixup> fixups_;
};

}
