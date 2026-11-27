#pragma once

#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "lang/lang.h"
#include "common/error.h"

#include <sstream>
#include <string>

namespace native_test {

// every module test runs a small script and looks at its printed output or at
// the int it returns. the jit stays off so a failing module cannot hide behind
// a bailout to the interpreter.
inline std::string eval_output(const std::string& src) {
    virex::program p = virex::compile_language(src, "nativetest");
    virex::heap h(1 << 20);
    std::ostringstream out;
    virex::vm_options o;
    o.jit = false;
    o.gc_threshold = 4096;
    o.out = &out;
    virex::vm m(p, h, o);
    m.run();
    return out.str();
}

inline std::int64_t eval_int(const std::string& src, virex::vm_options o = {}) {
    virex::program p = virex::compile_language(src, "nativetest");
    virex::heap h(1 << 20);
    o.jit = false;
    o.gc_threshold = 4096;
    virex::vm m(p, h, o);
    virex::value v = m.run();
    if (!virex::is_int(v)) {
        throw std::runtime_error("expected an int result");
    }
    return virex::int_of(v);
}

inline bool run_fails(const std::string& src, virex::vm_options o = {}) {
    try {
        (void)eval_int(src, o);
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

// an uncaught runtime error leaves the machine as a vm_error. tests need the
// classification too, not only the text, so the fields travel back together.
struct caught_error {
    std::string message;
    std::string kind;
    std::string name;
    int code = 0;
    std::size_t pc = 0;
};

inline caught_error eval_error(const std::string& src) {
    try {
        (void)eval_output(src);
    } catch (const virex::vm_error& e) {
        caught_error out;
        out.message = e.what();
        out.kind = e.kind;
        out.name = e.name;
        out.code = e.code;
        out.pc = e.pc;
        return out;
    }
    throw std::runtime_error("expected the script to fail");
}

} // namespace native_test
