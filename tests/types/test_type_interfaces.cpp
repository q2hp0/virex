#include "test_harness.h"

#include "common/error.h"
#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "lang/lang.h"

#include <sstream>
#include <string>

namespace {

using namespace virex;

std::string run_source(const std::string& src) {
    program p = compile_language(src, "ifacetest");
    heap h(1 << 20);
    std::ostringstream out;
    vm_options o;
    o.jit = false;
    o.gc_threshold = 4096;
    o.out = &out;
    vm m(p, h, o);
    m.run();
    return out.str();
}

vm_error run_error(const std::string& src) {
    try {
        (void)run_source(src);
    } catch (const vm_error& e) {
        return e;
    }
    throw std::runtime_error("expected the script to fail");
}

bool compile_fails(const std::string& src) {
    try {
        (void)compile_language(src, "ifacetest");
    } catch (const lang_error&) {
        return true;
    }
    return false;
}

}

void test_type_interfaces() {
    using namespace virex;

    require_str(run_source(
        "interface Shape { fn area(self): real; }\n"
        "type Circle implements Shape { r: real, }\n"
        "fn Circle.area(self): real { return 3.0 * self.r * self.r; }\n"
        "fn measure(s: Shape): real { return s.area(); }\n"
        "fn main() { println(measure(Circle(2.0))); }\n"), "12.0\n",
        "interface annotation dispatches to the record method");

    require_str(run_source(
        "type Square { n: int, }\n"
        "interface Scaled { fn scale(self, by: int): Scaled; }\n"
        "fn Square.scale(self, by: int): Square {\n"
        "  return Square(self.n * by);\n"
        "}\n"
        "fn main() {\n"
        "  let s: Scaled = Square(3);\n"
        "  println(s.scale(4).n);\n"
        "}\n"), "12\n",
        "a record satisfies an interface structurally without implements");

    require_str(run_source(
        "type Counter { n: int, }\n"
        "interface Counted { fn get(self): real; }\n"
        "fn Counter.get(self): int { return self.n; }\n"
        "fn main() {\n"
        "  let c: Counted = Counter(9);\n"
        "  println(c.get());\n"
        "}\n"), "9\n", "covariant int return satisfies a real promise");

    require_str(run_source(
        "type Box implements Store { v: int, }\n"
        "interface Store { fn put(self, item: num): int; }\n"
        "fn Box.put(self, item: num): int { self.v = int(item); return self.v; }\n"
        "fn main() { println(Box(0).put(5)); }\n"), "5\n",
        "interface may be declared after the type that implements it");

    require_str(run_source(
        "type Maybe { v: int, }\n"
        "interface Shape { fn area(self): real; }\n"
        "fn Maybe.area(self): real { return float(self.v); }\n"
        "fn use(s: Shape?): real {\n"
        "  if (s == null) { return 0; }\n"
        "  return s.area();\n"
        "}\n"
        "fn main() { println(use(null)); println(use(Maybe(3))); }\n"),
        "0\n3.0\n", "optional interface accepts null");

    vm_error structural = run_error(
        "interface Shape { fn area(self): real; }\n"
        "type Dot { x: int, }\n"
        "fn use(s: Shape): real { return s.area(); }\n"
        "fn main() { println(use(Dot(1))); }\n");
    require_str(structural.kind, "type", "structural mismatch kind");
    require_str(structural.name, "check_type", "structural mismatch origin");
    require(std::string(structural.what()).find("expected Shape") !=
                std::string::npos,
            "structural mismatch names the interface");

    require(compile_fails(
                "interface Shape { fn area(self): real; }\n"
                "type Dot implements Shape { x: int, }\n"
                "fn main() { println(Dot(1).x); }\n"),
            "a missing method fails the implements check");

    require(compile_fails(
                "interface Shape { fn area(self): real; }\n"
                "type Dot implements Shape { x: int, }\n"
                "fn Dot.area(self): string { return \"no\"; }\n"
                "fn main() { println(Dot(1).x); }\n"),
            "an incompatible return fails the implements check");

    require(compile_fails(
                "interface Sink { fn put(self, n: int): int; }\n"
                "type Box implements Sink { v: int, }\n"
                "fn Box.put(self, n: string): int { return 1; }\n"
                "fn main() { println(Box(0).v); }\n"),
            "an incompatible parameter fails the implements check");

    require(compile_fails(
                "interface Sink { fn put(self, n: int): int; }\n"
                "type Box implements Sink { v: int, }\n"
                "fn Box.put(self, n: int, extra: int): int { return 1; }\n"
                "fn main() { println(Box(0).v); }\n"),
            "a parameter count mismatch fails the implements check");

    require(compile_fails(
                "type Box implements Missing { v: int, }\n"
                "fn main() { println(Box(1).v); }\n"),
            "an unknown interface is a compile error");

    require(compile_fails(
                "interface Shape { fn area(self): real; }\n"
                "type A implements Shape { v: int, }\n"
                "type B implements Shape, Shape { w: int, }\n"
                "fn A.area(self): real { return 1.0; }\n"
                "fn B.area(self): real { return 1.0; }\n"
                "fn main() { println(A(1).v + B(2).w); }\n"),
            "listing the same interface twice is an error");

    require(compile_fails(
                "type A implements Shape { v: int, }\n"
                "interface Shape { fn area(self): real; }\n"
                "fn A.area(self): int { return 1; }\n"
                "interface Shape { fn area(self): real; }\n"
                "fn main() { println(A(1).v); }\n"),
            "duplicate interface declarations are rejected");

    // a method that returns any still satisfies a concrete promise because
    // gradual typing keeps an unannotated boundary unchecked
    require_str(run_source(
        "interface Shape { fn area(self): real; }\n"
        "type Free implements Shape { v: int, }\n"
        "fn Free.area(self) { return self.v; }\n"
        "fn main() { println(Free(6).area()); }\n"), "6\n",
        "an unannotated return is compatible with an interface promise");
}
