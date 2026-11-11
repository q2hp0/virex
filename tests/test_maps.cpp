#include "test_harness.h"

#include "bytecode/assembler.h"
#include "common/error.h"
#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "lang/lang.h"

#include <sstream>
#include <string>

namespace {

std::int64_t run_int(const std::string& src, bool jit = false, std::size_t heap_bytes = 1 << 20) {
    virex::program p = virex::assemble(src, "maptest");
    virex::heap h(heap_bytes);
    virex::vm_options o;
    o.jit = jit;
    o.hot_threshold = 4;
    o.gc_threshold = 256;
    virex::vm m(p, h, o);
    return virex::int_of(m.run());
}

std::int64_t eval_lang(const std::string& src, bool use_jit = false) {
    virex::program p = virex::compile_language(src, "maplang");
    virex::heap h(1 << 20);
    virex::vm_options o;
    o.jit = use_jit;
    o.hot_threshold = 2;
    o.gc_threshold = 1024;
    virex::vm m(p, h, o);
    return virex::int_of(m.run());
}

// here be dragons
std::string eval_lang_output(const std::string& src) {
    virex::program p = virex::compile_language(src, "maplang");
    virex::heap h(1 << 20);
    std::ostringstream out;
    virex::vm_options o;
    o.jit = false;
    o.gc_threshold = 1024;
    o.out = &out;
    virex::vm m(p, h, o);
    m.run();
    return out.str();
}

}

void test_maps() {
    using namespace virex;

    // basic set/get on int keys, bytecode level
    require_eq(run_int(
        ".function main 0 1\n"
        "  new_map\n"
        "  store_local 0\n"
        "  load_local 0\n"
        "  push 1\n"
        "  push 100\n"
        "  map_set\n"
        "  pop\n"
        "  load_local 0\n"
        "  push 1\n"
        "  map_get\n"
        "  ret\n"), 100, "map set/get int key");

    // overwriting an existing key updates in place, pair count stays 1
    require_eq(run_int(
        ".function main 0 1\n"
        "  new_map\n"
        "  store_local 0\n"
        "  load_local 0\n"
        "  push 5\n"
        "  push 10\n"
        "  map_set\n"
        "  pop\n"
        "  load_local 0\n"
        "  push 5\n"
        "  push 20\n"
        "  map_set\n"
        "  pop\n"
        "  load_local 0\n"
        "  map_len\n"
        "  ret\n"), 1, "map overwrite keeps one pair");

    require_eq(run_int(
        ".function main 0 1\n"
        "  new_map\n"
        "  store_local 0\n"
        "  load_local 0\n"
        "  push 5\n"
        "  push 10\n"
        "  map_set\n"
        "  pop\n"
        "  load_local 0\n"
        "  push 5\n"
        "  push 20\n"
        "  map_set\n"
        "  pop\n"
        "  load_local 0\n"
        "  push 5\n"
        "  map_get\n"
        "  ret\n"), 20, "map overwrite replaces value");

    // map_has
    require_eq(run_int(
        ".function main 0 1\n"
        "  new_map\n"
        "  store_local 0\n"
        "  load_local 0\n"
        "  push 7\n"
        "  push 1\n"
        "  map_set\n"
        "  pop\n"
        "  load_local 0\n"
        "  push 7\n"
        "  map_has\n"
        "  ret\n"), 1, "map has present key");

    require_eq(run_int(
        ".function main 0 1\n"
        "  new_map\n"
        "  store_local 0\n"
        "  load_local 0\n"
        "  push 7\n"
        "  map_has\n"
        "  ret\n"), 0, "map has missing key");

    // map_delete removes a key and reports whether it existed
    require_eq(run_int(
        ".function main 0 1\n"
        "  new_map\n"
        "  store_local 0\n"
        "  load_local 0\n"
        "  push 9\n"
        "  push 42\n"
        "  map_set\n"
        "  pop\n"
        "  load_local 0\n"
        "  push 9\n"
        "  map_delete\n"
        "  pop\n"
        "  load_local 0\n"
        "  push 9\n"
        "  map_has\n"
        "  ret\n"), 0, "map delete removes key");

    require_eq(run_int(
        ".function main 0 1\n"
        "  new_map\n"
        "  store_local 0\n"
        "  load_local 0\n"
        "  push 9\n"
        "  map_delete\n"
        "  ret\n"), 0, "map delete on missing key returns false");

    // several keys, map_len tracks pair count
    require_eq(run_int(
        ".function main 0 1\n"
        "  new_map\n"
        "  store_local 0\n"
        "  load_local 0\n"
        "  push 1\n"
        "  push 10\n"
        "  map_set\n"
        "  push 2\n"
        "  push 20\n"
        "  map_set\n"
        "  push 3\n"
        "  push 30\n"
        "  map_set\n"
        "  pop\n"
        "  load_local 0\n"
        "  map_len\n"
        "  ret\n"), 3, "map_set chains and map_len counts pairs");

    // string keys compare by content, not identity: two separately built
    // strings with the same bytes must hit the same slot.
    require_eq(run_int(
        ".function main 0 2\n"
        "  new_map\n"
        "  store_local 0\n"
        "  push_string \"hello\"\n"
        "  push_string \" world\"\n"
        "  str_concat\n"
        "  store_local 1\n"
        "  load_local 0\n"
        "  load_local 1\n"
        "  push 7\n"
        "  map_set\n"
        "  pop\n"
        "  load_local 0\n"
        "  push_string \"hello world\"\n"
        "  map_get\n"
        "  ret\n"), 7, "map string key equality is by content");

    // len() on a map returns the pair count too (same as map_len)
    require_eq(run_int(
        ".function main 0 1\n"
        "  new_map\n"
        "  store_local 0\n"
        "  load_local 0\n"
        "  push 1\n"
        "  push 1\n"
        "  map_set\n"
        "  push 2\n"
        "  push 1\n"
        "  map_set\n"
        "  pop\n"
        "  load_local 0\n"
        "  len\n"
        "  ret\n"), 2, "generic len() works on maps");

    // get on a missing key throws
    bool threw = false;
    try {
        run_int(
            ".function main 0 1\n"
            "  new_map\n"
            "  store_local 0\n"
            "  load_local 0\n"
            "  push 1\n"
            "  map_get\n"
            "  ret\n");
    } catch (const vm_error&) {
        threw = true;
    }
    require(threw, "map_get on missing key throws");

    // maps survive garbage collection while reachable, through a local slot
    require_eq(run_int(
        ".function main 0 1\n"
        "  new_map\n"
        "  store_local 0\n"
        "  load_local 0\n"
        "  push 1\n"
        "  push 55\n"
        "  map_set\n"
        "  pop\n"
        "  gc\n"
        "  load_local 0\n"
        "  push 1\n"
        "  map_get\n"
        "  ret\n", false, 1 << 16), 55, "map survives a gc cycle while reachable");

    // the .vx language surface: map(), set, get, has, del, maplen
    require_eq(eval_lang(
        "fn main() {\n"
        "  var m = map();\n"
        "  set(m, 1, 10);\n"
        "  set(m, 2, 20);\n"
        "  return get(m, 1) + get(m, 2);\n"
        "}\n"), 30, "vx map set/get");

    require_eq(eval_lang(
        "fn main() {\n"
        "  var m = map();\n"
        "  set(m, 1, 10);\n"
        "  if (has(m, 1)) {\n"
        "    return 1;\n"
        "  }\n"
        "  return 0;\n"
        "}\n"), 1, "vx map has");

    require_eq(eval_lang(
        "fn main() {\n"
        "  var m = map();\n"
        "  set(m, 1, 10);\n"
        "  del(m, 1);\n"
        "  if (has(m, 1)) {\n"
        "    return 1;\n"
        "  }\n"
        "  return 0;\n"
        "}\n"), 0, "vx map del");

    require_eq(eval_lang(
        "fn main() {\n"
        "  var m = map();\n"
        "  set(m, 1, 1);\n"
        "  set(m, 2, 1);\n"
        "  set(m, 3, 1);\n"
        "  return maplen(m);\n"
        "}\n"), 3, "vx maplen");

    require_str(eval_lang_output(
        "fn main() {\n"
        "  var m = map();\n"
        "  set(m, 1, 2);\n"
        "  print(m);\n"
        "}\n"), "{1: 2}\n", "vx map prints as key: value pairs");
}
// somehow this works
// im just the janitor
