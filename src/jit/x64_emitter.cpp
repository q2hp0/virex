#include "jit/x64_emitter.h"

#include <stdexcept>
#include <utility>

namespace virex {

namespace {

std::uint8_t raw(reg r) {
    return static_cast<std::uint8_t>(r);
}

}
// this part very complex
// so dont edit if you broke it  you should fix it
void x64_emitter::emit_u8(std::uint8_t v) {
    code_.push_back(v);
}

void x64_emitter::emit_u32(std::uint32_t v) {
    for (int i = 0; i < 4; ++i) {
        code_.push_back(static_cast<std::uint8_t>((v >> (8 * i)) & 0xff));
    }
}

void x64_emitter::emit_u64(std::uint64_t v) {
    for (int i = 0; i < 8; ++i) {
        code_.push_back(static_cast<std::uint8_t>((v >> (8 * i)) & 0xff));
    }
}

void x64_emitter::rex(bool w, reg r, reg x, reg b) {
    std::uint8_t v = 0x40;
    if (w) v |= 0x08;
    if ((raw(r) >> 3) & 1) v |= 0x04;
    if ((raw(x) >> 3) & 1) v |= 0x02;
    if ((raw(b) >> 3) & 1) v |= 0x01;
    // the bare 0x40 prefix does nothing, so it is dropped instead of emitted for
    // every instruction that stays inside the low eight registers
    if (v != 0x40) {
        emit_u8(v);
    }
}

void x64_emitter::modrm(std::uint8_t mod, std::uint8_t r, std::uint8_t rm) {
    emit_u8(static_cast<std::uint8_t>((mod << 6) | ((r & 7) << 3) | (rm & 7)));
}

void x64_emitter::sib(std::uint8_t scale, std::uint8_t index, std::uint8_t base) {
    emit_u8(static_cast<std::uint8_t>(((scale & 3) << 6) |
                                      ((index & 7) << 3) |
                                      (base & 7)));
}

void x64_emitter::mem_modrm(reg r, reg base, std::int32_t disp) {
    std::uint8_t b = raw(base);
    // a base of rsp or r12 needs a sib byte just to say no index, because rm 100
    // is how x86 spells that particular special case
    if ((b & 7) == 4) {
        modrm(2, raw(r), 4);
        sib(0, 4, 4);
    } else {
        modrm(2, raw(r), b & 7);
    }
    emit_u32(static_cast<std::uint32_t>(disp));
}

void x64_emitter::mov_imm64(reg dst, std::uint64_t v) {
    // a full sixty four bit immediate costs ten bytes, which is why the thirty
    // two bit form exists and gets used everywhere it fits
    rex(true, reg::rax, reg::rax, dst);
    emit_u8(static_cast<std::uint8_t>(0xB8 + (raw(dst) & 7)));
    emit_u64(v);
}

void x64_emitter::mov_imm32(reg dst, std::uint32_t v) {
    rex(false, reg::rax, reg::rax, dst);
    emit_u8(static_cast<std::uint8_t>(0xB8 + (raw(dst) & 7)));
    emit_u32(v);
}

void x64_emitter::mov_reg_reg(reg dst, reg src) {
    rex(true, src, reg::rax, dst);
    emit_u8(0x89);
    modrm(3, raw(src), raw(dst));
}

void x64_emitter::mov_reg32_reg32(reg dst, reg src) {
    rex(false, src, reg::rax, dst);
    emit_u8(0x89);
    modrm(3, raw(src), raw(dst));
}

void x64_emitter::mov_reg_mem(reg dst, reg base, std::int32_t disp) {
    rex(true, dst, reg::rax, base);
    emit_u8(0x8B);
    mem_modrm(dst, base, disp);
}

void x64_emitter::mov_mem_reg(reg base, std::int32_t disp, reg src) {
    rex(true, src, reg::rax, base);
    emit_u8(0x89);
    mem_modrm(src, base, disp);
}

void x64_emitter::mov_mem_reg32(reg base, std::int32_t disp, reg src) {
    // a four byte store, used for the small jit state fields that sit next to
    // each other and would otherwise be trampled by an eight byte write
    rex(false, src, reg::rax, base);
    emit_u8(0x89);
    mem_modrm(src, base, disp);
}

void x64_emitter::lea(reg dst, reg base, reg index, std::uint8_t scale, std::int32_t disp) {
    rex(true, dst, index, base);
    emit_u8(0x8D);
    modrm(2, raw(dst), 4);
    sib(scale, raw(index), raw(base));
    emit_u32(static_cast<std::uint32_t>(disp));
}

void x64_emitter::add_reg_reg(reg dst, reg src) {
    rex(true, src, reg::rax, dst);
    emit_u8(0x01);
    modrm(3, raw(src), raw(dst));
}

void x64_emitter::sub_reg_reg(reg dst, reg src) {
    rex(true, src, reg::rax, dst);
    emit_u8(0x29);
    modrm(3, raw(src), raw(dst));
}

void x64_emitter::and_reg_reg(reg dst, reg src) {
    rex(true, src, reg::rax, dst);
    emit_u8(0x21);
    modrm(3, raw(src), raw(dst));
}

void x64_emitter::or_reg_reg(reg dst, reg src) {
    rex(true, src, reg::rax, dst);
    emit_u8(0x09);
    modrm(3, raw(src), raw(dst));
}

void x64_emitter::xor_reg_reg(reg dst, reg src) {
    rex(true, src, reg::rax, dst);
    emit_u8(0x31);
    modrm(3, raw(src), raw(dst));
}

void x64_emitter::add_imm32(reg dst, std::int32_t v) {
    rex(true, reg::rax, reg::rax, dst);
    emit_u8(0x81);
    modrm(3, 0, raw(dst));
    emit_u32(static_cast<std::uint32_t>(v));
}

void x64_emitter::sub_imm32(reg dst, std::int32_t v) {
    rex(true, reg::rax, reg::rax, dst);
    emit_u8(0x81);
    modrm(3, 5, raw(dst));
    emit_u32(static_cast<std::uint32_t>(v));
}

void x64_emitter::and_imm32(reg dst, std::int32_t v) {
    rex(true, reg::rax, reg::rax, dst);
    emit_u8(0x81);
    modrm(3, 4, raw(dst));
    emit_u32(static_cast<std::uint32_t>(v));
}

void x64_emitter::imul_reg_reg(reg dst, reg src) {
    rex(true, dst, reg::rax, src);
    emit_u8(0x0F);
    emit_u8(0xAF);
    modrm(3, raw(dst), raw(src));
}

void x64_emitter::neg_reg(reg r) {
    rex(true, reg::rax, reg::rax, r);
    emit_u8(0xF7);
    modrm(3, 3, raw(r));
}

void x64_emitter::sar_imm(reg r, std::uint8_t bits) {
    rex(true, reg::rax, reg::rax, r);
    emit_u8(0xC1);
    modrm(3, 7, raw(r));
    emit_u8(bits);
}

void x64_emitter::shr_imm(reg r, std::uint8_t bits) {
    rex(true, reg::rax, reg::rax, r);
    emit_u8(0xC1);
    modrm(3, 5, raw(r));
    emit_u8(bits);
}

void x64_emitter::shl_imm(reg r, std::uint8_t bits) {
    rex(true, reg::rax, reg::rax, r);
    emit_u8(0xC1);
    modrm(3, 4, raw(r));
    emit_u8(bits);
}

void x64_emitter::sar_cl(reg r) {
    rex(true, reg::rax, reg::rax, r);
    emit_u8(0xD3);
    modrm(3, 7, raw(r));
}

void x64_emitter::shr_cl(reg r) {
    rex(true, reg::rax, reg::rax, r);
    emit_u8(0xD3);
    modrm(3, 5, raw(r));
}

void x64_emitter::shl_cl(reg r) {
    rex(true, reg::rax, reg::rax, r);
    emit_u8(0xD3);
    modrm(3, 4, raw(r));
}

void x64_emitter::test_reg_reg(reg a, reg b) {
    rex(true, b, reg::rax, a);
    emit_u8(0x85);
    modrm(3, raw(b), raw(a));
}

void x64_emitter::cmp_reg_reg(reg a, reg b) {
    rex(true, b, reg::rax, a);
    emit_u8(0x39);
    modrm(3, raw(b), raw(a));
}

void x64_emitter::setcc(cc cond, reg dst) {
    rex(false, reg::rax, reg::rax, dst);
    emit_u8(0x0F);
    emit_u8(static_cast<std::uint8_t>(0x90 + static_cast<std::uint8_t>(cond)));
    modrm(3, 0, raw(dst));
}

void x64_emitter::movzx_r32_r8(reg dst, reg src) {
    rex(false, dst, reg::rax, src);
    emit_u8(0x0F);
    emit_u8(0xB6);
    modrm(3, raw(dst), raw(src));
}

void x64_emitter::cmovcc(cc cond, reg dst, reg src) {
    rex(false, dst, reg::rax, src);
    emit_u8(0x0F);
    emit_u8(static_cast<std::uint8_t>(0x40 + static_cast<std::uint8_t>(cond)));
    modrm(3, raw(dst), raw(src));
}

void x64_emitter::push_reg(reg r) {
    rex(false, reg::rax, reg::rax, r);
    emit_u8(static_cast<std::uint8_t>(0x50 + (raw(r) & 7)));
}

void x64_emitter::pop_reg(reg r) {
    rex(false, reg::rax, reg::rax, r);
    emit_u8(static_cast<std::uint8_t>(0x58 + (raw(r) & 7)));
}

void x64_emitter::ret() {
    emit_u8(0xC3);
}

void x64_emitter::cqo() {
    emit_u8(0x48);
    emit_u8(0x99);
}

void x64_emitter::idiv_reg(reg r) {
    rex(true, reg::rax, reg::rax, r);
    emit_u8(0xF7);
    modrm(3, 7, raw(r));
}

std::size_t x64_emitter::new_label() {
    labels_.push_back(0);
    return labels_.size() - 1;
}

void x64_emitter::bind(std::size_t label) {
    if (label >= labels_.size()) {
        throw std::logic_error("bad jit label");
    }
    labels_[label] = code_.size();
}

void x64_emitter::jmp_label(std::size_t label) {
    emit_u8(0xE9);
    std::size_t at = code_.size();
    emit_u32(0);
    fixups_.push_back(fixup{at, label});
}

void x64_emitter::jcc_label(cc cond, std::size_t label) {
    emit_u8(0x0F);
    emit_u8(static_cast<std::uint8_t>(0x80 + static_cast<std::uint8_t>(cond)));
    std::size_t at = code_.size();
    emit_u32(0);
    fixups_.push_back(fixup{at, label});
}

void x64_emitter::patch() {
    for (const auto& f : fixups_) {
        if (f.label >= labels_.size()) {
            throw std::logic_error("unbound jit label");
        }
        auto target = static_cast<std::int64_t>(labels_[f.label]);
        // the displacement is counted from the byte after the four byte field, so
        // the plus four is not optional and definitely not a typo
        auto here = static_cast<std::int64_t>(f.at + 4);
        auto rel = target - here;
        if (rel < -2147483648LL || rel > 2147483647LL) {
            throw std::logic_error("jit branch is too far");
        }
        auto r = static_cast<std::uint32_t>(static_cast<std::int32_t>(rel));
        for (int i = 0; i < 4; ++i) {
            code_[f.at + static_cast<std::size_t>(i)] =
                static_cast<std::uint8_t>((r >> (8 * i)) & 0xff);
        }
    }
    fixups_.clear();
}

std::vector<std::uint8_t> x64_emitter::finish() {
    patch();
    return std::move(code_);
}

}
