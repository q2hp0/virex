#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_native_xml() {
    require_str(native_test::eval_output(R"VX(fn main() {
    let source = "<?xml version=\"1.0\"?><!-- head --><!DOCTYPE catalog [ <!ENTITY demo \"x\"> ]><catalog owner=\"sam &amp; co\" open='yes'><book id=\"1\" lang=\"en\"><title>Tom &amp; Jerry</title><price currency=\"usd\">9.99</price></book><book id=\"2\"><title><![CDATA[Raw <tag> & text]]></title><price currency=\"eur\">7.50</price></book><empty/><text>a&#65;&#x42;c</text></catalog>";
    let root = xml_parse(source);
    println(xml_name(root));
    println(xml_attr(root, "owner"));
    println(xml_attr(root, "open"));
    println(xml_attr(root, "missing") == null);
    println(xml_attr(root, "missing", "fallback"));
    println(len(xml_children(root)));
    let kids = xml_children(root);
    println(xml_name(kids[0]));
    println(xml_attr(kids[0], "lang"));
    println(xml_attr(kids[1], "lang", "none"));
    let titles = xml_find(root, "title");
    println(len(titles));
    println(xml_text(titles[0]));
    println(xml_text(titles[1]));
    let prices = xml_find(root, "price");
    println(xml_attr(prices[0], "currency"));
    println(xml_text(prices[0]));
    println(xml_name(xml_find(root, "empty")[0]));
    println(xml_text(xml_find(root, "text")[0]));
    println(len(xml_find(root, "missing")));
    println(xml_find(root, "book")[1] == kids[1]);

    let compact = "<a x=\"1\" y=\"two\"><b>text</b><c/><d>&lt;x&gt;</d></a>";
    let built = xml_build(xml_parse(compact));
    println(built);
    println(built == compact);

    let attrs = map();
    set(attrs, "id", "7");
    let child = xml_element("item", null, ["a & b"]);
    let list_node = xml_element("list", attrs, [child]);
    println(xml_build(list_node));
    println(xml_name(list_node));
    println(xml_attr(list_node, "id"));
    println(xml_text(child));
    println(len(xml_find(list_node, "item")));
    println(xml_build(xml_element("empty")));
    println(xml_build(child));
    println(xml_build(xml_parse("<r> spaced </r>")));
}
)VX"),
                R"OUT(catalog
sam & co
yes
1
fallback
4
book
en
none
2
Tom & Jerry
Raw <tag> & text
usd
9.99
empty
aABc
0
1
<a x="1" y="two"><b>text</b><c/><d>&lt;x&gt;</d></a>
1
<list id="7"><item>a &amp; b</item></list>
list
7
a & b
1
<empty/>
<item>a &amp; b</item>
<r> spaced </r>
)OUT",
                "xml parsing, lookups and writing agree");

    require(native_test::run_fails("fn main() { xml_parse(\"\"); }\n"),
            "an empty document raises");
    require(native_test::run_fails("fn main() { xml_parse(\"hello<a/>\"); }\n"),
            "text before the root raises");
    require(native_test::run_fails("fn main() { xml_parse(\"<a/><b/>\"); }\n"),
            "a second root raises");
    require(native_test::run_fails("fn main() { xml_parse(\"<a/>tail\"); }\n"),
            "text after the root raises");
    require(native_test::run_fails("fn main() { xml_parse(\"<a></b>\"); }\n"),
            "a mismatched closing tag raises");
    require(native_test::run_fails("fn main() { xml_parse(\"<a>\"); }\n"),
            "an unclosed element raises");
    require(native_test::run_fails("fn main() { xml_parse(\"<a x=\\\"1\\\" x=\\\"2\\\"/>\"); }\n"),
            "a duplicate attribute raises");
    require(native_test::run_fails("fn main() { xml_parse(\"<a x=1/>\"); }\n"),
            "an unquoted attribute raises");
    require(native_test::run_fails("fn main() { xml_parse(\"<a>&bogus;</a>\"); }\n"),
            "an unknown entity raises");
    require(native_test::run_fails("fn main() { xml_parse(\"<a>&amp</a>\"); }\n"),
            "an unterminated entity raises");
    require(native_test::run_fails("fn main() { xml_parse(\"<a>&#xZZ;</a>\"); }\n"),
            "a bad hex reference raises");
    require(native_test::run_fails("fn main() { xml_parse(\"<a>&#0;</a>\"); }\n"),
            "a zero code point raises");
    require(native_test::run_fails("fn main() { xml_parse(\"<a>&#xD800;</a>\"); }\n"),
            "a surrogate code point raises");
    require(native_test::run_fails("fn main() { xml_parse(\"<a x=\\\"<\\\"/>\"); }\n"),
            "a less than sign in an attribute raises");
    require(native_test::run_fails("fn main() { xml_parse(\"<a><!-- x</a>\"); }\n"),
            "an unterminated comment raises");
    require(native_test::run_fails("fn main() { xml_parse(\"<!DOCTYPE a\"); }\n"),
            "an unterminated doctype raises");
    require(native_test::run_fails("fn main() { xml_parse(\"<a><![CDATA[x</a>\"); }\n"),
            "an unterminated cdata section raises");
    require(native_test::run_fails("fn main() { xml_parse(\"<1a/>\"); }\n"),
            "a name starting with a digit raises");
    require(native_test::run_fails("fn main() { xml_parse(\"<a!b/>\"); }\n"),
            "a bad name character raises");
    require(native_test::run_fails("fn main() { let s = \"\"; for i in range(0, 140) { s += \"<a>\"; } xml_parse(s); }\n"),
            "an overly deep document raises");
    require(native_test::run_fails("fn main() { xml_name(1); }\n"),
            "xml_name expects a node map");
    require(native_test::run_fails("fn main() { xml_name(map()); }\n"),
            "a node without a name raises");
    require(native_test::run_fails("fn main() { xml_element(\"1a\"); }\n"),
            "xml_element rejects an invalid name");
    require(native_test::run_fails("fn main() { xml_element(\"a\", [1]); }\n"),
            "attrs must be a map");
    require(native_test::run_fails("fn main() { let m = map(); set(m, 1, \"x\"); xml_element(\"a\", m); }\n"),
            "attribute keys must be text");
    require(native_test::run_fails("fn main() { let m = map(); set(m, \"x\", 1); xml_element(\"a\", m); }\n"),
            "attribute values must be text");
    require(native_test::run_fails("fn main() { xml_element(\"a\", null, [1]); }\n"),
            "content must be text or nodes");
    require(native_test::run_fails("fn main() { let m = map(); set(m, \"name\", \"a\"); xml_element(\"r\", null, [m]); }\n"),
            "a child node must be complete");
    require(native_test::run_fails("fn main() { xml_attr(1, \"x\"); }\n"),
            "xml_attr expects a node map");
    require(native_test::run_fails("fn main() { let m = map(); set(m, \"name\", \"a\"); xml_attr(m, \"x\"); }\n"),
            "a node without attrs raises");
    require(native_test::run_fails("fn main() { xml_text(1); }\n"),
            "xml_text expects a node map");
    require(native_test::run_fails("fn main() { let m = map(); set(m, \"name\", \"a\"); set(m, \"attrs\", map()); xml_children(m); }\n"),
            "a node without content raises");
    require(native_test::run_fails("fn main() { xml_build(1); }\n"),
            "xml_build expects a node map");
    require(native_test::run_fails("fn main() { let m = map(); set(m, \"name\", \"a\"); xml_build(m); }\n"),
            "a node without attrs raises");
    require(native_test::run_fails("fn main() { let n = xml_element(\"a\"); set(get(n, \"attrs\"), 1, \"x\"); xml_build(n); }\n"),
            "build rejects a non text attribute key");
    require(native_test::run_fails("fn main() { let n = xml_element(\"a\"); set(get(n, \"attrs\"), \"x\", 1); xml_build(n); }\n"),
            "build rejects a non text attribute value");
    require(native_test::run_fails("fn main() { let n = xml_element(\"a\"); push(get(n, \"content\"), 1); xml_build(n); }\n"),
            "build rejects non text content");
    require(native_test::run_fails("fn main() { let n = xml_element(\"a\"); push(get(n, \"content\"), n); xml_build(n); }\n"),
            "build rejects a node cycle");
    require(native_test::run_fails("fn main() { let root = xml_element(\"a\"); let cur = root; for i in range(0, 140) { let next = xml_element(\"a\"); push(get(cur, \"content\"), next); cur = next; } xml_build(root); }\n"),
            "build rejects excessive depth");
    require(native_test::run_fails("fn main() { xml_find(1, \"a\"); }\n"),
            "xml_find expects a node map");
    require(native_test::run_fails("fn main() { let n = xml_element(\"a\"); push(get(n, \"content\"), n); xml_find(n, \"a\"); }\n"),
            "find rejects a node cycle");
}
