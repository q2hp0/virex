#include "test_harness.h"

#include "stdlib/native/eval.h"

#include <string>

namespace {

std::string quote_vx(const std::string& source) {
    std::string out = "\"";
    for (char c : source) {
        switch (c) {
        case '\\':
            out += "\\\\";
            break;
        case '"':
            out += "\\\"";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            out += c;
            break;
        }
    }
    out += '"';
    return out;
}

std::string script(const std::string& config, const std::string& body) {
    return "fn main() {\n  let c = toml_parse(" + quote_vx(config) +
           ");\n" + body + "}\n";
}

} // namespace

void test_native_toml() {
    const std::string config = R"TOML(# sample
title = "virex"
enabled = true
count = 42
hexlet = 0xff
octal = 0o17
binary = 0b1010
ratio = 1.5
exponent = 1e3
negative = -17
negmin = -4611686018427387904
multiline = """
line one
line two"""
literal = 'C:\path'
escaped = "a\tb\u00e9"
when = 1979-05-27 07:32:00Z
paths = ["/a", "/b"]
numbers = [
  1,
  2,
  3,
]
point = { x = 1, y = 2 }
matrix = [[1, 2], [3, 4]]
empty = []
owner.name = "sam"
owner.age = 30

[server]
host = "localhost"
port = 8080
nested.flag = false

[server.tls]
enabled = true

[[users]]
name = "a"

[[users]]
name = "b"

[users.extra]
note = "last row"

["quoted.key"]
value = 9
)TOML";

    const std::string body = R"VX(
  println(toml_get(c, "title"));
  println(toml_get(c, "enabled"));
  println(toml_get(c, "count"));
  println(toml_get(c, "hexlet"));
  println(toml_get(c, "octal"));
  println(toml_get(c, "binary"));
  println(toml_get(c, "ratio"));
  println(toml_get(c, "exponent"));
  println(toml_get(c, "negative"));
  println(toml_get(c, "negmin"));
  println(toml_get(c, "multiline"));
  println(toml_get(c, "literal"));
  println(toml_get(c, "escaped"));
  println(toml_get(c, "when"));
  println(toml_get(c, "paths.1"));
  println(toml_get(c, "numbers.1"));
  println(toml_get(c, "point.y"));
  println(toml_get(c, "matrix.1.0"));
  println(len(toml_get(c, "empty")));
  println(toml_get(c, "owner.name"));
  println(toml_get(c, "owner.age"));
  println(toml_get(c, "server.host"));
  println(toml_get(c, "server.port"));
  println(toml_get(c, "server.nested.flag"));
  println(toml_get(c, "server.tls.enabled"));
  println(toml_get(c, "users.0.name"));
  println(toml_get(c, "users.1.name"));
  println(toml_get(c, "users.extra.note"));
  println(toml_get(c, ["quoted.key", "value"]));
  println(toml_has(c, "server.port"));
  println(toml_has(c, "server.missing"));
  println(toml_get(c, "server.missing", "fallback"));
  println(toml_get(c, "server.missing") == null);
  println(toml_get(c, "paths.9", -1));
)VX";

    require_str(native_test::eval_output(script(config, body)),
                "virex\n1\n42\n255\n15\n10\n1.5\n1000.0\n-17\n"
                "-4611686018427387904\nline one\nline two\nC:\\path\n"
                "a\tb\xc3\xa9\n1979-05-27 07:32:00Z\n/b\n2\n2\n3\n0\n"
                "sam\n30\nlocalhost\n8080\n0\n1\na\nb\nlast row\n9\n1\n0\n"
                "fallback\n1\n-1\n",
                "tables, dotted keys, arrays and arrays of tables resolve");

    const std::string extra = R"TOML(a = 1_000
b = "x" # trailing comment
c = { nested = { deep = 2 }, list = [1, 2] }
d = [
  # a comment inside an array
  1,
  2,
]
e = '''
raw \n stays
'''
[f]
g = true
)TOML";
    const std::string extra_body = R"VX(
  println(toml_get(c, "a"));
  println(toml_get(c, "c.nested.deep"));
  println(len(toml_get(c, "c.list")));
  println(len(toml_get(c, "d")));
  println(toml_get(c, "e"));
  println(toml_get(c, "f.g"));
  println(toml_has(c, ["f", "g"]));
)VX";

    require_str(native_test::eval_output(script(extra, extra_body)),
                "1000\n2\n2\n2\nraw \\n stays\n\n1\n1\n",
                "underscores, inline tables, literal strings and comments work");

    require(native_test::run_fails(
                "fn main() { toml_parse(\"a = 1\\na = 2\\n\"); }\n"),
            "a duplicate key raises");
    require(native_test::run_fails(
                "fn main() { toml_parse(\"a =\\n\"); }\n"),
            "a key without a value raises");
    require(native_test::run_fails(
                "fn main() { toml_parse(\"a = 01\\n\"); }\n"),
            "a leading zero raises");
    require(native_test::run_fails(
                "fn main() { toml_parse(\"a = 4611686018427387904\\n\"); }\n"),
            "an integer above the language maximum raises");
    require(native_test::run_fails(
                "fn main() { toml_parse(\"a = \\\"\\\\q\\\"\\n\"); }\n"),
            "an unknown escape raises");
    require(native_test::run_fails(
                "fn main() { toml_parse(\"a = \\\"open\\n\"); }\n"),
            "an unterminated single line string raises");
    require(native_test::run_fails(
                "fn main() { toml_parse(\"a = { x = 1, }\\n\"); }\n"),
            "an inline table cannot end with a comma");
    require(native_test::run_fails(
                "fn main() { toml_parse(\"[a\\n\"); }\n"),
            "an unclosed table header raises");
    require(native_test::run_fails(
                "fn main() { toml_parse(\"a = [1, 2\\n\"); }\n"),
            "an unclosed array raises");
    require(native_test::run_fails(
                "fn main() { toml_parse(\"a = 1x\\n\"); }\n"),
            "a number that runs into text raises");
    require(native_test::run_fails(
                "fn main() { toml_parse(\"a = 1.\\n\"); }\n"),
            "a float without fraction digits raises");
    require(native_test::run_fails(
                "fn main() { toml_parse(\"a = @\\n\"); }\n"),
            "an unknown value start raises");
    require(native_test::run_fails(
                "fn main() { toml_parse(\"[a]\\n[[a]]\\n\"); }\n"),
            "an array of tables cannot replace a table");
    require(native_test::run_fails(
                "fn main() { toml_get(1, \"a\"); }\n"),
            "toml_get expects a map");
    require(native_test::run_fails(
                "fn main() { let c = toml_parse(\"\"); toml_get(c, \"\"); }\n"),
            "an empty path segment raises");

    const std::string writer_script = R"VX(fn main() {
    let doc = map();
    set(doc, "title", "virex");
    set(doc, "count", 42);
    set(doc, "ratio", 0.25);
    set(doc, "whole", 2.0);
    set(doc, "on", 1);
    set(doc, "tags", ["a", "b"]);
    set(doc, "grid", [[1, 2], [3, 4]]);

    let server = map();
    set(server, "host", "localhost");
    set(server, "port", 8080);
    let limits = map();
    set(limits, "max", 10);
    set(server, "limits", limits);
    set(doc, "server", server);

    let first = map();
    set(first, "name", "one");
    let second = map();
    set(second, "name", "two");
    set(second, "port", 443);
    set(doc, "rows", [first, second]);

    let holder = map();
    let deep = map();
    set(deep, "value", 9);
    set(holder, "deep", deep);
    set(doc, "holder", holder);

    println(toml_build(doc));
}
)VX";
    require_str(native_test::eval_output(writer_script),
                R"OUT(title = "virex"
count = 42
ratio = 0.25
whole = 2.0
on = 1
tags = ["a", "b"]
grid = [[1, 2], [3, 4]]

[server]
host = "localhost"
port = 8080

[server.limits]
max = 10

[[rows]]
name = "one"

[[rows]]
name = "two"
port = 443

[holder]

[holder.deep]
value = 9

)OUT",
                "toml_build writes scalars before table headers");

    const std::string quoting_script = R"VX(fn main() {
    let simple = map();
    set(simple, "name", "line\nquote\"back\\tab\t");
    set(simple, "path", "/tmp/a b");
    set(simple, "ctrl", "a\x01b");
    set(simple, "weird key", "x");
    set(simple, "a.b", 7);
    set(simple, "numbers", [1, 2, 3]);
    set(simple, "nested", [[1, 2], [3, 4]]);
    set(simple, "empty", []);
    println(toml_build(simple));

    let one = map();
    set(one, "a", 1);
    let two = map();
    set(two, "b", 2);
    let mixed = map();
    set(mixed, "items", [one, 5, two]);
    println(toml_build(mixed));

    let blank = map();
    println("[" + toml_build(blank) + "]");
    let only_table = map();
    set(only_table, "empty", map());
    println(toml_build(only_table));
}
)VX";
    require_str(native_test::eval_output(quoting_script),
                R"OUT(name = "line\nquote\"back\\tab\t"
path = "/tmp/a b"
ctrl = "a\u0001b"
"weird key" = "x"
"a.b" = 7
numbers = [1, 2, 3]
nested = [[1, 2], [3, 4]]
empty = []

items = [{a = 1}, 5, {b = 2}]

[]
[empty]

)OUT",
                "toml_build quotes keys, escapes text and inlines mixed values");

    const std::string roundtrip_script = R"VX(fn main() {
    let doc = map();
    set(doc, "title", "round");
    set(doc, "a.b", 7);
    let server = map();
    set(server, "host", "localhost");
    let limits = map();
    set(limits, "max", 10);
    set(server, "limits", limits);
    set(doc, "server", server);
    let row = map();
    set(row, "name", "only");
    set(doc, "rows", [row]);
    let one = map();
    set(one, "a", 1);
    let two = map();
    set(two, "b", 2);
    set(doc, "items", [one, 5, two]);
    let again = toml_parse(toml_build(doc));
    println(toml_get(again, "title"));
    println(toml_get(again, ["a.b"]));
    println(toml_get(again, "server.host"));
    println(toml_get(again, "server.limits.max"));
    println(toml_get(again, "rows.0.name"));
    println(toml_get(again, "items.0.a"));
    println(toml_get(again, "items.2.b"));
}
)VX";
    require_str(native_test::eval_output(roundtrip_script),
                "round\n7\nlocalhost\n10\nonly\n1\n2\n",
                "a built document parses back into the same values");

    require(native_test::run_fails(
                "fn main() { toml_build([1, 2]); }\n"),
            "toml_build expects a map");
    require(native_test::run_fails(
                "fn main() { let m = map(); set(m, \"x\", null); "
                "toml_build(m); }\n"),
            "a null value raises");
    require(native_test::run_fails(
                "type Point { x, y }\n"
                "fn main() { let m = map(); set(m, \"p\", Point(1, 2)); "
                "toml_build(m); }\n"),
            "a record value raises");
    require(native_test::run_fails(
                "fn main() { let m = map(); set(m, 1, \"x\"); "
                "toml_build(m); }\n"),
            "a non string key raises");
    require(native_test::run_fails(
                "fn main() { let m = map(); set(m, \"self\", m); "
                "toml_build(m); }\n"),
            "a map cycle raises");
    require(native_test::run_fails(
                "fn main() { let l = [1]; push(l, l); let m = map(); "
                "set(m, \"l\", l); toml_build(m); }\n"),
            "a list cycle raises");
    require(native_test::run_fails(
                "fn main() { let root = map(); let cur = root; "
                "for i in range(0, 140) { let next = map(); "
                "set(cur, \"n\", next); cur = next; } toml_build(root); }\n"),
            "a document deeper than the limit raises");
}
