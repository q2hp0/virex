#include "test_harness.h"

#include "common/json_writer.h"

#include <cmath>
#include <string>

namespace {

virex::json_value parse_ok(const std::string& text) {
    virex::json_value out;
    std::string error;
    require(virex::json_value::parse(text, out, error), "json parses");
    require(error.empty(), "parse error is cleared");
    return out;
}

void parse_fails(const std::string& text, const std::string& what) {
    virex::json_value out;
    std::string error;
    require(!virex::json_value::parse(text, out, error), what);
    require(!error.empty(), what + " reports an error");
}

} // namespace

void test_lsp_json() {
    using namespace virex;

    json_value root = parse_ok(
        "{\"name\":\"virex\",\"n\":-12.5e2,\"ok\":true,"
        "\"none\":null,\"items\":[1,2,3],\"text\":\"A\\u00e9\\ud83d\\ude00\"}");
    require(root.is_object(), "object kind");
    require(root.find("name") != nullptr, "name present");
    require_str(root.find("name")->as_string(), "virex", "string value");
    require(root.find("n")->as_number() == -1250.0, "exponent number");
    require(root.find("ok")->as_bool(), "true value");
    require(root.find("none")->is_null(), "null value");
    require_eq(static_cast<std::int64_t>(root.find("items")->items().size()), 3,
               "array length");
    require_str(root.find("text")->as_string(), "A\xc3\xa9\xf0\x9f\x98\x80",
                "unicode escapes decode to utf-8");

    json_value empty_object = parse_ok("{}");
    require(empty_object.is_object(), "empty object");
    json_value empty_array = parse_ok("[]");
    require(empty_array.is_array(), "empty array");
    require_eq(static_cast<std::int64_t>(parse_ok("\"x\"").as_string().size()),
               1, "top level string");

    parse_fails("{\"a\":1} trailing", "trailing data is rejected");
    parse_fails("{\"a\" 1}", "missing colon is rejected");
    parse_fails("\"unterminated", "unterminated string is rejected");
    parse_fails("[1,]", "trailing comma is rejected");
    parse_fails("\"\\ud83d\"", "unpaired high surrogate is rejected");
    parse_fails("\"\\udc00\"", "unpaired low surrogate is rejected");
    parse_fails("{} {}", "second value is rejected");

    json_value out = json_value::make_object();
    out.set("n", json_value::make_number(42));
    out.set("half", json_value::make_number(1.5));
    out.set("control", json_value::make_string(std::string(1, '\x01')));
    out.set("quote", json_value::make_string("a\"b\\c"));
    const std::string dumped = out.dump(0);
    require(dumped.find("\"n\": 42") != std::string::npos,
            "integer numbers dump without a fraction");
    require(dumped.find("\"half\": 1.5") != std::string::npos,
            "real numbers keep their fraction");
    require(dumped.find("\\u0001") != std::string::npos,
            "control characters are escaped");
    require(dumped.find("a\\\"b\\\\c") != std::string::npos,
            "quotes and backslashes are escaped");

    json_value parsed_dump = parse_ok(dumped);
    require(parsed_dump.find("quote")->as_string() == "a\"b\\c",
            "escaped dump parses back");

    json_value duplicate = parse_ok("{\"a\":1,\"a\":2}");
    require(duplicate.find("a")->as_number() == 2.0,
            "later duplicate wins on lookup");

    json_value undefined = json_value::make_number(std::nan(""));
    require_str(undefined.dump(0), "null", "non finite numbers become null");
}
