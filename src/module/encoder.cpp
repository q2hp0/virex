#include "module/encoder.h"

namespace virex {

vxc_module program_to_vxc(const program& p) {
    vxc_module m;
    m.name = p.name;
    m.code = p.code;
    m.global_count = p.global_count;
    m.functions.reserve(p.functions.size());
    for (const auto& f : p.functions) {
        vxc_function out;
        out.name = f.name;
        out.arity = f.arity;
        out.min_arity = f.min_arity;
        out.locals = f.locals;
        out.slots = f.slots;
        out.entry = f.entry;
        out.end = f.end;
        out.max_stack = f.max_stack;
        m.functions.push_back(std::move(out));
    }
    m.lines = p.lines;
    m.files = p.files;
    m.members = p.members;
    m.structs = p.structs;
    m.native_names = p.native_names;
    return m;
}

program vxc_to_program(const vxc_module& m) {
    program p;
    p.name = m.name;
    p.code = m.code;
    p.global_count = m.global_count;
    p.functions.reserve(m.functions.size());
    for (const auto& f : m.functions) {
        function_info out;
        out.name = f.name;
        out.arity = f.arity;
        out.min_arity = m.version >= 8 ? f.min_arity : f.arity;
        out.locals = f.locals;
        out.slots = f.slots;
        out.entry = f.entry;
        out.end = f.end;
        out.max_stack = f.max_stack;
        p.functions.push_back(std::move(out));
    }
    p.lines = m.lines;
    p.files = m.files;
    p.members = m.members;
    p.structs = m.structs;
    p.native_names = m.native_names;
    return p;
}

}
