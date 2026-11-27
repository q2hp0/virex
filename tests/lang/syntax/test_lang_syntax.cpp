#include "test_harness.h"

#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "lang/lang.h"

#include <exception>
#include <sstream>
#include <string>

namespace {

std::string eval_output(const std::string& src) {
    virex::program p = virex::compile_language(src, "syntaxtest");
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

std::string eval_output_jit(const std::string& src) {
    virex::program p = virex::compile_language(src, "syntaxtest");
    virex::heap h(1 << 20);
    std::ostringstream out;
    virex::vm_options o;
    o.jit = true;
    o.hot_threshold = 2;
    o.gc_threshold = 4096;
    o.out = &out;
    virex::vm m(p, h, o);
    m.run();
    return out.str();
}

bool eval_fails(const std::string& src) {
    try {
        (void)eval_output(src);
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

} // namespace

void test_lang_syntax() {
    require_str(eval_output(
        "fn main() { println([1, 2, 3,]); }\n"),
        "[1, 2, 3]\n", "trailing comma in a list literal");

    require_str(eval_output(
        "fn add_two(a, b,) { return a + b; }\n"
        "fn main() { println(add_two(4, 5,)); }\n"),
        "9\n", "trailing commas in parameters and a call");

    require_str(eval_output(
        "fn main() {\n"
        "  let f = fn (a, b,) { return a * b; };\n"
        "  println(f(3, 4,));\n"
        "}\n"),
        "12\n", "trailing commas in a lambda");

    require_str(eval_output(
        "type Point { x, y }\n"
        "fn main() { let p = Point(7, 8,); println(p.y); }\n"),
        "8\n", "trailing comma in a constructor call");

    require_str(eval_output(
        "fn main() {\n"
        "  let f = fn (x,) { return x; };\n"
        "  let g = fn (a, b,) { return a + b; };\n"
        "  println(f(1,));\n"
        "  println(g(2, 3,));\n"
        "}\n"),
        "1\n5\n", "single and multiple trailing commas in call values");

    require_str(eval_output(
        "fn main() {\n"
        "  let m = {\"b\": 2, \"a\": 1,};\n"
        "  println(get(m, \"a\"));\n"
        "  println(get(m, \"b\"));\n"
        "}\n"),
        "1\n2\n", "map literal with string keys and a trailing comma");

    require_str(eval_output(
        "fn main() { let m = {}; println(maplen(m)); }\n"),
        "0\n", "empty map literal");

    require_str(eval_output(
        "fn main() {\n"
        "  let m = {};\n"
        "  m[\"a\"] = 1;\n"
        "  m[2] = \"two\";\n"
        "  println(m[\"a\"]);\n"
        "  println(m[2]);\n"
        "  println(m[\"missing\"]);\n"
        "  println(m);\n"
        "}\n"),
        "1\ntwo\nnull\n{\"a\": 1, 2: \"two\"}\n",
        "map index reads and writes");

    require_str(eval_output(
        "fn main() {\n"
        "  let m = {\"n\": 1};\n"
        "  m[\"n\"] += 4;\n"
        "  m[\"n\"] *= 2;\n"
        "  println(m[\"n\"]);\n"
        "  m[\"new\"] ?" "?= 9;\n"
        "  m[\"new\"] ?" "?= 3;\n"
        "  println(m[\"new\"]);\n"
        "}\n"),
        "10\n9\n", "compound and coalescing assignment on map entries");

    require_str(eval_output(
        "fn key() { println(\"key\"); return \"k\"; }\n"
        "fn val() { println(\"val\"); return 5; }\n"
        "fn main() {\n"
        "  let m = {\"nested\": {}};\n"
        "  m[\"nested\"][\"x\"] = 3;\n"
        "  println(m[\"nested\"][\"x\"]);\n"
        "  m[key()] = val();\n"
        "  println(m[\"k\"]);\n"
        "}\n"),
        "3\nkey\nval\n5\n", "nested map index writes and single evaluation");

    require_str(eval_output(
        "fn main() {\n"
        "  let k = \"x\";\n"
        "  let m = {k: 9, \"n\": {\"v\": 3}};\n"
        "  println(get(m, k));\n"
        "  println(get(get(m, \"n\"), \"v\"));\n"
        "}\n"),
        "9\n3\n", "map literals with expression keys and nested maps");

    require_str(eval_output(
        "fn main() {\n"
        "  let a = null;\n"
        "  let b = 0;\n"
        "  println(a ?? 5);\n"
        "  println(b ?? 5);\n"
        "}\n"),
        "5\n0\n", "null coalescing picks the non-null side");

    require_str(eval_output(
        "fn side() { println(\"side\"); return 7; }\n"
        "fn main() {\n"
        "  println(null ?? side());\n"
        "  println(0 ?? side());\n"
        "}\n"),
        "side\n7\n0\n", "null coalescing only evaluates the fallback when needed");

    require_str(eval_output(
        "fn main() { println((null ?? null) ?? 9); }\n"),
        "9\n", "null coalescing chains to the right");

    require_str(eval_output(
        "fn main() { println(1..5); println(0..0); println(5..1); }\n"),
        "[1, 2, 3, 4]\n[]\n[]\n", "range literal is half open");

    require_str(eval_output(
        "fn main() {\n"
        "  let a = 2;\n"
        "  let b = 4;\n"
        "  println(a..b);\n"
        "  println((a + 1)..(b + 2));\n"
        "  println(len(1..5));\n"
        "}\n"),
        "[2, 3]\n[3, 4, 5]\n4\n", "range literal accepts expressions");

    require_str(eval_output(
        "fn main() {\n"
        "  var a = null;\n"
        "  a ?" "?= 5;\n"
        "  println(a);\n"
        "  a ?" "?= 9;\n"
        "  println(a);\n"
        "}\n"),
        "5\n5\n", "coalescing assignment on a local");

    require_str(eval_output(
        "fn side() { println(\"side\"); return 7; }\n"
        "fn main() {\n"
        "  var a = null;\n"
        "  a ?" "?= side();\n"
        "  a ?" "?= side();\n"
        "  println(a);\n"
        "}\n"),
        "side\n7\n", "coalescing assignment evaluates the fallback lazily");

    require_str(eval_output(
        "type Box { v }\n"
        "fn main() {\n"
        "  let xs = [null, 2];\n"
        "  xs[0] ?" "?= 3;\n"
        "  xs[1] ?" "?= 9;\n"
        "  println(xs);\n"
        "  let b = Box(null);\n"
        "  b.v ?" "?= 8;\n"
        "  println(b.v);\n"
        "}\n"),
        "[3, 2]\n8\n", "coalescing assignment on places");

    require_str(eval_output(
        "fn main() {\n"
        "  let n = 2;\n"
        "  let x = match (n) { case 1: 10; case 2, 3: 20; default: 30; };\n"
        "  println(x);\n"
        "}\n"),
        "20\n", "match expression picks the first matching case");

    require_str(eval_output(
        "fn main() {\n"
        "  let n = 9;\n"
        "  println(match (n) { case 1, 2: \"small\"; default: \"other\"; });\n"
        "}\n"),
        "other\n", "match expression uses the default branch");

    require_str(eval_output(
        "fn side() { println(\"side\"); return 1; }\n"
        "fn main() {\n"
        "  println(match (2) { case 1: side(); case 2: 7; default: side(); });\n"
        "}\n"),
        "7\n", "match expression only evaluates the chosen branch");

    require_str(eval_output(
        "fn main() {\n"
        "  let n = 2;\n"
        "  let s = match (n) {\n"
        "    case 1, 2: match (n) { case 1: \"one\"; default: \"two\"; };\n"
        "    default: \"many\";\n"
        "  };\n"
        "  println(s);\n"
        "  println([match (n) { case 2: 7; default: 0; }, 9]);\n"
        "}\n"),
        "two\n[7, 9]\n", "match expressions nest and work inside literals");

    require_str(eval_output(
        "fn main() {\n"
        "  match (2) { case 1: { println(\"one\"); } default: { println(\"other\"); } }\n"
        "  println(match (2) { case 2: 5; default: 0; });\n"
        "}\n"),
        "other\n5\n", "match statement and match expression coexist");

    require_str(eval_output(
        "fn main() {\n"
        "  let name = \"virex\";\n"
        "  let n = 3;\n"
        "  println(\"hello ${name}!\");\n"
        "  println(\"${n} + ${n} = ${n + n}\");\n"
        "}\n"),
        "hello virex!\n3 + 3 = 6\n", "string interpolation with names and expressions");

    require_str(eval_output(
        "fn twice(x) { return x * 2; }\n"
        "fn main() {\n"
        "  let n = 3;\n"
        "  println(\"${ {\"k\": twice(n)} }\");\n"
        "  println(\"outer ${\"inner ${n}\"}\");\n"
        "  println(\"${ [1, 2] } ${null}\");\n"
        "}\n"),
        "{\"k\": 6}\nouter inner 3\n[1, 2] null\n",
        "string interpolation accepts nested expressions and strings");

    require_str(eval_output(
        "fn side() { println(\"side\"); return 1; }\n"
        "fn main() {\n"
        "  println(\"${side()}\");\n"
        "  println(\"escaped \\$ and ${2}\");\n"
        "  println(len(\"${1}${2}\"));\n"
        "}\n"),
        "side\n1\nescaped $ and 2\n2\n",
        "interpolated values evaluate once and work inside other expressions");

    require_str(eval_output(
        "fn add(a, b = 10) { return a + b; }\n"
        "fn chained(a, b = 2, c = a + b) { return a + b + c; }\n"
        "fn typed(x: int = 5) { return x; }\n"
        "fn main() {\n"
        "  println(add(1));\n"
        "  println(add(1, 2));\n"
        "  println(add(1, null));\n"
        "  println(add(add(1)));\n"
        "  println(chained(1));\n"
        "  println(typed());\n"
        "}\n"),
        "11\n3\n11\n21\n6\n5\n",
        "default parameters fill missing arguments and accept explicit null");

    require_str(eval_output(
        "fn side() { println(\"side\"); return 1; }\n"
        "fn opt(x = side()) { return x; }\n"
        "fn main() {\n"
        "  println(opt(7));\n"
        "  println(opt());\n"
        "}\n"),
        "7\nside\n1\n", "a default expression only runs when the argument is missing");

    require_str(eval_output(
        "type Box { value }\n"
        "fn Box.get(self, fallback = 99) {\n"
        "  if (self.value == null) { return fallback; }\n"
        "  return self.value;\n"
        "}\n"
        "fn main() {\n"
        "  let b = Box(null);\n"
        "  println(b.get());\n"
        "  println(b.get(null));\n"
        "  let mul = fn (x, y = 4) { return x * y; };\n"
        "  println(mul(3));\n"
        "  println(mul(3, 5));\n"
        "  let base = 8;\n"
        "  let use_base = fn (x = base) { return x; };\n"
        "  println(use_base());\n"
        "  fn local(n, step = 2) { return n + step; }\n"
        "  println(local(1));\n"
        "  println(local(1, 3));\n"
        "}\n"),
        "99\n99\n12\n15\n8\n3\n4\n",
        "defaults work on methods, lambdas, captures and local functions");

    require(eval_fails(
        "fn bad(a = 1, b) { return b; }\n"
        "fn main() { println(bad(2)); }\n"),
        "defaults must be trailing parameters");

    require(eval_fails(
        "fn need(a, b) { return a + b; }\n"
        "fn main() { println(need(1)); }\n"),
        "too few required arguments are rejected");

    require_str(eval_output(
        "fn main() {\n"
        "  let i = 5;\n"
        "  println(i++);\n"
        "  println(i);\n"
        "  println(++i);\n"
        "  println(i);\n"
        "  println(i--);\n"
        "  println(i);\n"
        "  let r = 2.5;\n"
        "  println(r++);\n"
        "  println(r);\n"
        "}\n"),
        "5\n6\n7\n7\n7\n6\n2.5\n3.5\n",
        "prefix and postfix increment and decrement yield the right value");

    require_str(eval_output(
        "type Point { x }\n"
        "fn pick() { println(\"pick\"); return 1; }\n"
        "fn main() {\n"
        "  let xs = [1, 2];\n"
        "  println(xs[pick()]++);\n"
        "  println(xs[1]);\n"
        "  let m = {\"k\": 10};\n"
        "  println(m[\"k\"]--);\n"
        "  println(m[\"k\"]);\n"
        "  let p = Point(4);\n"
        "  println(p.x++);\n"
        "  println(p.x);\n"
        "}\n"),
        "pick\n2\n3\n10\n9\n4\n5\n",
        "increment and decrement accept index and field places without reevaluating them");

    require_str(eval_output(
        "fn make() {\n"
        "  let n = 1;\n"
        "  let bump = fn() { n++; };\n"
        "  bump();\n"
        "  return n;\n"
        "}\n"
        "fn main() {\n"
        "  let x: int = 2;\n"
        "  println(++x);\n"
        "  println(make());\n"
        "  let sum = 0;\n"
        "  for (let i = 0; i < 3; i++) { sum += i; }\n"
        "  println(sum);\n"
        "}\n"),
        "3\n2\n3\n", "increment works on typed locals, captures and for steps");

    require_str(eval_output_jit(
        "fn main() {\n"
        "  let xs = [1, 2];\n"
        "  let i = 0;\n"
        "  while (i < 150) { xs[0]++; i++; }\n"
        "  println(xs[0]);\n"
        "}\n"),
        "151\n", "increment lowers to ordinary bytecode that the jit can run");

    require(eval_fails(
        "fn main() { let x = 1; println((x + 1)++); }\n"),
        "postfix increment requires an assignable place");
    require(eval_fails(
        "fn main() { let x = 1; println(++(x + 1)); }\n"),
        "prefix increment requires an assignable place");

    require_str(eval_output(
        "fn side(x) { println(\"side \" + str(x)); return x; }\n"
        "fn main() {\n"
        "  let a = 0;\n"
        "  a ||= side(1);\n"
        "  println(a);\n"
        "  let b = 5;\n"
        "  b ||= side(2);\n"
        "  println(b);\n"
        "  let c = 1;\n"
        "  c &&= side(3);\n"
        "  println(c);\n"
        "  let d = 0;\n"
        "  d &&= side(4);\n"
        "  println(d);\n"
        "}\n"),
        "side 1\n1\n5\nside 3\n3\n0\n",
        "logical assignments keep the right side lazy on simple variables");

    require_str(eval_output(
        "type Flag { on }\n"
        "fn side(x) { println(\"side \" + str(x)); return x; }\n"
        "fn pick() { println(\"pick\"); return 0; }\n"
        "fn main() {\n"
        "  let p = Flag(0);\n"
        "  p.on ||= side(5);\n"
        "  println(p.on);\n"
        "  let xs = [0];\n"
        "  xs[pick()] ||= side(6);\n"
        "  println(xs[0]);\n"
        "  xs[0] &&= side(7);\n"
        "  println(xs[0]);\n"
        "}\n"),
        "side 5\n5\npick\nside 6\n6\nside 7\n7\n",
        "logical assignments work on places without reevaluating the index");

    require(eval_fails(
        "fn main() { let x: int = 0; x ||= \"s\"; }\n"),
        "logical assignment still checks the declared type");
}
