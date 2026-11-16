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
    program p = compile_language(src, "fieldtest");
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

}

void test_type_records() {
    using namespace virex;

    require_str(run_source(
        "type Point { x: int, y: int, }\n"
        "fn main() {\n"
        "  let p = Point(1, 2);\n"
        "  p.x = 3;\n"
        "  p.y += 4;\n"
        "  println(p.x * 10 + p.y);\n"
        "}\n"), "36\n", "typed fields accept matching values");

    require_str(run_source(
        "type Box { size: real, }\n"
        "fn main() {\n"
        "  let b = Box(3);\n"
        "  println(b.size);\n"
        "}\n"), "3\n", "real field accepts an int");

    require_str(run_source(
        "type Box { value: int?, }\n"
        "fn main() {\n"
        "  let a = Box(null);\n"
        "  let b = Box(4);\n"
        "  println(a.value);\n"
        "  println(b.value);\n"
        "}\n"), "null\n4\n", "optional field accepts null and its base");

    require_str(run_source(
        "type Inner { v: int, }\n"
        "type Outer { inner: Inner, }\n"
        "fn main() {\n"
        "  let o = Outer(Inner(7));\n"
        "  println(o.inner.v);\n"
        "}\n"), "7\n", "record typed field accepts the named record");

    require_str(run_source(
        "type Box { f: fn, }\n"
        "fn main() {\n"
        "  let b = Box(fn(x) { return x + 1; });\n"
        "  println(b.f(4));\n"
        "}\n"), "5\n", "function field accepts a closure");

    require_str(run_source(
        "type Bag { items: list, table: map, label: string, }\n"
        "fn main() {\n"
        "  let b = Bag([1, 2], map(), \"ok\");\n"
        "  println(len(b.items));\n"
        "  println(b.label);\n"
        "}\n"), "2\nok\n", "list, map, and string fields");

    vm_error constructed = run_error(
        "type Point { x: int, y: int, }\n"
        "fn main() { let p = Point(1, \"bad\"); println(p.x); }\n");
    require_str(constructed.kind, "type", "constructor mismatch kind");
    require_str(constructed.name, "new_struct", "constructor mismatch origin");
    require(std::string(constructed.what()).find("field y of Point") !=
                std::string::npos,
            "constructor mismatch names the field");

    vm_error stored = run_error(
        "type Point { x: int, }\n"
        "fn main() { let p = Point(1); p.x = \"bad\"; println(p.x); }\n");
    require_str(stored.kind, "type", "field store mismatch kind");
    require_str(stored.name, "store_field", "field store mismatch origin");

    vm_error nested = run_error(
        "type Inner { v: int, }\n"
        "type Outer { inner: Inner, }\n"
        "fn main() {\n"
        "  let o = Outer(Inner(1));\n"
        "  o.inner = \"bad\";\n"
        "}\n");
    require_str(nested.name, "store_field", "nested field store origin");
    require(std::string(nested.what()).find("expected Inner") !=
                std::string::npos,
            "nested field names the record type");

    vm_error optional = run_error(
        "type Box { value: int?, }\n"
        "fn main() { let b = Box(\"bad\"); println(b.value); }\n");
    require_str(optional.name, "new_struct", "optional field still checks base");

    vm_error numeric = run_error(
        "type Box { n: int, }\n"
        "fn main() { let b = Box(1.5); println(b.n); }\n");
    require_str(numeric.name, "new_struct", "int field rejects a real");
}
