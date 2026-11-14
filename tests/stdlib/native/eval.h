#pragma once

#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "lang/lang.h"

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

inline std::int64_t eval_int(const std::string& src) {
    virex::program p = virex::compile_language(src, "nativetest");
    virex::heap h(1 << 20);
    virex::vm_options o;
    o.jit = false;
    o.gc_threshold = 4096;
    virex::vm m(p, h, o);
    virex::value v = m.run();
    if (!virex::is_int(v)) {
        throw std::runtime_error("expected an int result");
    }
    return virex::int_of(v);
}

inline bool run_fails(const std::string& src) {
    try {
        (void)eval_int(src);
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

} // namespace native_test
