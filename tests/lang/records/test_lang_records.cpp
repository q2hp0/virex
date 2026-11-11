#include "test_harness.h"

#include "common/error.h"
#include "gc/heap/heap.h"
// vibes only
#include "interpreter/vm.h"
#include "lang/lang.h"
#include "module/encoder.h"
#include "module/vxc_format.h"

#include <sstream>
#include <string>
#include <vector>

namespace {

std::int64_t eval_int(const std::string& src, bool gc_stress = false) {
    virex::program p = virex::compile_language(src, "recordtest");
    virex::heap h(1 << 20);
    virex::vm_options o;
    o.jit = false;
    o.gc_threshold = 4096;
    o.gc_stress = gc_stress;
    virex::vm m(p, h, o);
    virex::value v = m.run();
    require(virex::is_int(v), "expected an int result");
    return virex::int_of(v);
}
// probably tbh

std::string eval_output(const std::string& src) {
    virex::program p = virex::compile_language(src, "recordtest");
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

// absolutely maybe
bool compile_fails(const std::string& src) {
    try {
        (void)virex::compile_language(src, "recordtest");
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

bool run_fails(const std::string& src) {
    try {
        (void)eval_int(src);
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

}
// vibe check failed

void test_lang_records() {
    using namespace virex;

    require_eq(eval_int(
        "type Point { x, y }\n"
        "fn main() {\n"
        "  let p = Point(3, 4);\n"
        "  return p.x * 10 + p.y;\n"
        "}"), 34, "constructor and field read");

    require_eq(eval_int(
        "type Point { x, y }\n"
        "fn main() {\n"
        "  let p = Point(1, 2);\n"
        "  p.x = 7;\n"
        "  p.y += 5;\n"
        "  return p.x * 10 + p.y;\n"
        "}"), 77, "field write and compound write");

    require_eq(eval_int(
        "type Point { x, y }\n"
        "fn Point.sum(self) { return self.x + self.y; }\n"
        "fn main() {\n"
        "  let p = Point(6, 9);\n"
        "  return p.sum();\n"
        "}"), 15, "method call with self");

    require_eq(eval_int(
        "type Counter { n }\n"
        "fn Counter.bump(self, by) {\n"
        "  self.n += by;\n"
        "  return self;\n"
        "}\n"
        "fn main() {\n"
        "  let c = Counter(1);\n"
        "  let d = c.bump(2).bump(3).bump(4);\n"
        "  return d.n;\n"
        "}"), 10, "chained method calls return the receiver");

    require_eq(eval_int(
        "type Inner { v }\n"
        "type Outer { inner, tag }\n"
        "fn main() {\n"
        "  let o = Outer(Inner(5), 1);\n"
        "  o.inner.v += 2;\n"
        "  o.tag = o.inner.v;\n"
        "  return o.tag;\n"
        "}"), 7, "nested field assignment");

    require_eq(eval_int(
        "type Point { x, y }\n"
        "fn main() {\n"
        "  let p = Point(1, 2);\n"
        "  p.x = p.y;\n"
        "  return p.x;\n"
        "}"), 2, "right hand side sees the old record");

    require_str(eval_output(
        "type Point { x, y }\n"
        "fn main() {\n"
        "  print(Point(1, 2));\n"
        "}"), "Point{x: 1, y: 2}\n", "record formatting");

    require_eq(eval_int(
        "type Node { value, next }\n"
        "fn main() {\n"
        "  let head = null;\n"
        "  let i = 0;\n"
        "  while (i < 500) {\n"
        "    head = Node(i, head);\n"
        "    i += 1;\n"
        "  }\n"
        "  let sum = 0;\n"
        "  let p = head;\n"
        "  while (p != null) {\n"
        "    sum += p.value;\n"
        "    p = p.next;\n"
        "  }\n"
        "  return sum;\n"
        "}", true), 124750, "records survive gc stress");

    require_eq(eval_int(
        "type Box { v }\n"
        "fn Box.get(self) { return self.v; }\n"
        "fn main() {\n"
        "  let xs = [Box(1), Box(2), Box(3)];\n"
        "  let total = 0;\n"
        "  for (b in xs) { total += b.get(); }\n"
        "  return total;\n"
        "}"), 6, "methods on records inside collections");

    require(compile_fails(
        "type Point { x, y }\n"
        "fn main() { return Point(1); }\n"), "constructor arity is checked");

    require(compile_fails(
        "type Point { x, y }\n"
        "fn main() { let p = Point(1, 2); return p.z; }\n"),
        "unknown field is rejected");

    require(compile_fails(
        "type A { x, x }\n"
        "fn main() { return 0; }\n"), "duplicate fields are rejected");

    require(compile_fails(
        "type A { x }\n"
        "fn A.f() { return 1; }\n"
        "fn A.f() { return 2; }\n"
        "fn main() { return 0; }\n"), "duplicate methods are rejected");

    require(run_fails(
        "type A { x }\n"
        "fn main() { let a = A(1); return a.missing(); }\n"),
        "missing method is a runtime error");

    // records must survive the on disk container, not just memory
    {
        const std::string src =
            "type Point { x, y }\n"
            "fn Point.sum(self) { return self.x + self.y; }\n"
            "fn main() {\n"
            "  let p = Point(11, 31);\n"
            "  return p.sum();\n"
            "}";
        virex::program p = virex::compile_language(src, "recordtest");
        virex::vxc_module mod = virex::program_to_vxc(p);
        std::vector<std::uint8_t> bytes = virex::encode_vxc(mod);
        virex::vxc_module back;
        require(virex::decode_vxc(bytes.data(), bytes.size(), back),
                "record module decodes");
        virex::program restored = virex::vxc_to_program(back);
        require(restored.structs.size() == 1, "record type survives the file");
        require(restored.members.size() >= 3, "member names survive the file");
        virex::heap h(1 << 20);
        virex::vm_options o;
        o.jit = false;
        virex::vm m(restored, h, o);
        virex::value v = m.run();
        require_eq(virex::int_of(v), 42, "record program runs after a roundtrip");
    }
}
