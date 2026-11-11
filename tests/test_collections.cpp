#include "test_harness.h"

#include "common/error.h"
// trust the compiler
#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "lang/lang.h"

#include <sstream>
#include <string>

// honestly idk
namespace {

std::int64_t run_lang(const std::string& src, bool jit = false, bool stress = false) {
    virex::program p = virex::compile_language(src, "collections");
    virex::heap h(1 << 20);
    virex::vm_options o;
    o.jit = jit;
    o.hot_threshold = 2;
    o.gc_threshold = 256;
    o.gc_stress = stress;
    virex::vm m(p, h, o);
    return virex::int_of(m.run());
}

// not my code
std::string run_lang_output(const std::string& src, bool jit = false) {
    virex::program p = virex::compile_language(src, "collections");
    virex::heap h(1 << 20);
    std::ostringstream out;
    virex::vm_options o;
    o.jit = jit;
    o.hot_threshold = 2;
    o.out = &out;
    virex::vm m(p, h, o);
    m.run();
    return out.str();
}

}

void test_collections() {
    // map keys and values return fresh lists in insertion order
    require_eq(run_lang(
        "fn main() {\n"
        "  var m = map();\n"
        "  set(m, 1, 10);\n"
        "  set(m, 2, 20);\n"
        "  var ks = keys(m);\n"
        "  var vs = values(m);\n"
        "  return len(ks) + len(vs) + ks[0] + ks[1] + vs[0] + vs[1];\n"
        "}\n"), 4 + 1 + 2 + 10 + 20, "map keys and values");

    // getor falls back for missing keys and clear empties the map
    require_eq(run_lang(
        "fn main() {\n"
        "  var m = map();\n"
        "  set(m, 1, 5);\n"
        "  var a = getor(m, 1, 9);\n"
        "  var b = getor(m, 2, 9);\n"
        "  clear(m);\n"
        "  return a + b + len(m) + maplen(m);\n"
        "}\n"), 5 + 9, "map getor and clear");

    // strings: upper, lower, trim, repeat, replace, chr, ord, contains
    require_str(run_lang_output(
        "fn main() {\n"
        "  print(upper(\"abc\"));\n"
        "  print(lower(\"ABC\"));\n"
        "  print(trim(\"  x  \"));\n"
        "  print(repeat(\"ab\", 3));\n"
        "  print(replace(\"a-b-c\", \"-\", \"+\"));\n"
        "  print(chr(65));\n"
        "  print(ord(\"Z\"));\n"
        "  print(contains(\"hello\", \"ell\"));\n"
        "  print(starts(\"hello\", \"he\"));\n"
        "  print(ends(\"hello\", \"lo\"));\n"
        "  print(starts(\"hello\", \"xx\"));\n"
        "}\n"), "ABC\nabc\nx\nababab\na+b+c\nA\n90\n1\n1\n1\n0\n",
        "string helpers");

    // for-in over a list
    require_eq(run_lang(
        "fn main() {\n"
        "  var xs = [1, 2, 3, 4];\n"
        "  var s = 0;\n"
        "  for (x in xs) { s += x; }\n"
        "  return s;\n"
        "}\n"), 10, "for-in over a list");

    // for-in without parentheses
    require_eq(run_lang(
        "fn main() {\n"
        "  var s = 0;\n"
        "  for x in [2, 3] { s += x; }\n"
        "  return s;\n"
        "}\n"), 5, "for-in without parentheses");

    // for-in over a map walks keys
    require_eq(run_lang(
        "fn main() {\n"
        "  var m = map();\n"
        "  set(m, \"a\", 1);\n"
        "  set(m, \"b\", 2);\n"
        "  var s = 0;\n"
        "  for (k in m) { s += get(m, k); }\n"
        "  return s;\n"
        "}\n"), 3, "for-in over map keys");

    // for-in over a string yields byte values
    require_eq(run_lang(
        "fn main() {\n"
        "  var s = 0;\n"
        "  for (ch in \"AB\") { s += ch; }\n"
        "  return s;\n"
        "}\n"), 65 + 66, "for-in over string bytes");

    // break and continue inside for-in
    require_eq(run_lang(
        "fn main() {\n"
        "  var s = 0;\n"
        "  for (x in [1, 2, 3, 4, 5]) {\n"
        "    if (x == 2) { continue; }\n"
        "    if (x == 4) { break; }\n"
        "    s += x;\n"
        "  }\n"
        "  return s;\n"
        "}\n"), 1 + 3, "break and continue in for-in");

    // the same loop survives aggressive collection while keys lists are live
    require_eq(run_lang(
        "fn main() {\n"
        "  var m = map();\n"
        "  var i = 0;\n"
        "  while (i < 20) { set(m, i, i * 2); i += 1; }\n"
        "  var s = 0;\n"
        "  for (k in m) { s += get(m, k); }\n"
        "  return s;\n"
        "}\n", false, true), 380, "for-in under gc stress");

    // jit parity for the new language surface
    require_eq(run_lang(
        "fn main() {\n"
        "  var m = map();\n"
        "  set(m, 1, 4);\n"
        "  set(m, 2, 5);\n"
        "  var s = 0;\n"
        "  for (v in values(m)) { s += v; }\n"
        "  return s + len(upper(\"ab\"));\n"
        "}\n", true), 9 + 2, "collections with jit enabled");
}
