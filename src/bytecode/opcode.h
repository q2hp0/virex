#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace virex {

enum class op : std::uint8_t {
    nop,
    push_int,
    push_null,
    push_string,
    pop,
    dup,
    swap,
    load_local,
    store_local,
    load_global,
    store_global,
    add,
    sub,
    mul,
    div,
    mod,
    neg,
    band,
    bor,
    bxor,
    shl,
    shr,
    eq,
    ne,
    lt,
    le,
    gt,
    ge,
    lnot,
    jmp,
    jz,
    jnz,
    call,
    ret,
    new_list,
    load_index,
    store_index,
    len,
    print,
    gc,
    halt,
    str_concat,
    str_slice,
    str_find,
    to_string,
    to_int,
    list_push,
    list_pop,
    list_insert,
    list_remove,
    new_map,
    map_get,
    map_set,
    map_has,
    map_delete,
    map_len,
    map_clear,
    map_keys,
    map_values,
    map_get_or,
    iter_keys,
    str_upper,
    str_lower,
    str_trim,
    str_starts,
    str_ends,
    str_contains,
    str_replace,
    str_repeat,
    chr,
    ord,
    assert_value,
    throw_value,
    try_begin,
    try_end,
    push_real,
    to_real,
    math_sqrt,
    math_pow,
    math_abs,
    math_min,
    math_max,
    math_floor,
    math_ceil,
    math_round,
    // appended after the floating point block so every older opcode keeps its
    // numeric value and old .vxc files stay readable
    new_struct,
    load_field,
    store_field,
    call_method,
    call_native,
    // first class functions. make_closure captures values into a heap object,
    // load/store_capture reach them from the function body, and call_value
    // invokes whatever function value is on the stack.
    make_closure,
    make_function,
    load_capture,
    store_capture,
    call_value,
    // a dotted call whose target may be either a method or a function valued
    // field. the vm checks the method table first and falls back to the field.
    call_member,
    // heap cells hold one value. functions that contain closures box their
    // captured locals into cells, so every closure over the same slot shares
    // the cell and sees writes made through the other closures.
    new_cell,
    load_cell,
    store_cell,
    // turn a container into an interleaved list of pairs. maps yield key then
    // value in insertion order, lists and strings yield index then element.
    // indexed for in steps through the result two entries at a time.
    iter_pairs,
    // membership test. left is the needle and right is a list, string, or
    // map. lists compare elements, strings search a substring or byte, and
    // maps test keys.
    contains,
    // validate the top of the stack against a declared type and leave the
    // value in place. the operand is the text form produced by the compiler's
    // type descriptor, and the operand layout matches push_string.
    check_type,
};

struct instruction {
    op code = op::nop;
    std::uint32_t offset = 0;
    std::uint32_t size = 0;
    std::int64_t imm = 0;
    std::uint32_t target = 0;
    std::uint32_t count = 0;
    std::uint16_t slot = 0;
    std::uint16_t fn = 0;
    std::uint16_t argc = 0;
    const std::uint8_t* data = nullptr;
    std::uint32_t data_len = 0;
};

const char* op_name(op code);
bool is_branch(op code);
// true when the instruction carries a code target that a peephole pass must
// relocate: branches and try_begin
bool has_target(op code);
bool ends_block(op code);

instruction decode(const std::uint8_t* code, std::size_t size, std::size_t offset);
std::string hex_bytes(const std::uint8_t* data, std::size_t size);

}
