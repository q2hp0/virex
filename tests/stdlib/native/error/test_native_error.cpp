#include "test_harness.h"

#include "stdlib/native/eval.h"

#include <cerrno>
#include <string>

using native_test::caught_error;
using native_test::eval_error;
using native_test::eval_int;

namespace {

// nested calls make the trace assertion meaningful; a one frame script could
// pass by accident even if frames were never recorded
const char* trace_script = R"(
fn load(path) {
    return fs_read_bytes(path);
}

fn main() {
    try {
        load("/virex/definitely/missing");
    } catch (e) {
        if (error_is(e) != 1) { return 1; }
        if (error_kind(e) != "os") { return 2; }
        if (error_name(e) != "fs_read_bytes") { return 3; }
        if (error_code(e) != 2) { return 4; }
        if (index_of(error_trace(e), "load") < 0) { return 5; }
        if (index_of(error_trace(e), "main") < 0) { return 6; }
        if (error_pc(e) < 0) { return 7; }
        return 0;
    }
    return 8;
}
)";

// each module reports through the same channel. the return value is a bitmask
// of the first failure so one run checks the whole set.
const char* module_script = R"(
fn main() {
    let failures = 0;
    try {
        json_decode("{");
    } catch (e) {
        if (error_is(e) != 1) { failures += 1; }
        if (error_name(e) != "json_decode") { failures += 2; }
    }
    try {
        regex_match("(", "x");
    } catch (e) {
        if (error_name(e) != "regex_match") { failures += 4; }
    }
    try {
        gzip_decompress("this is not gzip");
    } catch (e) {
        if (error_name(e) != "gzip_decompress") { failures += 8; }
    }
    try {
        compress_inflate("bad deflate");
    } catch (e) {
        if (error_name(e) != "compress_inflate") { failures += 16; }
    }
    return failures;
}
)";

const char* rethrow_script = R"(
fn inner() {
    return fs_read_bytes("/virex/definitely/missing");
}

fn main() {
    try {
        try {
            inner();
        } catch (e) {
            if (error_name(e) != "fs_read_bytes") { return 1; }
            throw e;
        }
    } catch (outer) {
        if (error_is(outer) != 1) { return 2; }
        if (error_name(outer) != "fs_read_bytes") { return 3; }
        if (error_message(outer) == "") { return 4; }
        return 0;
    }
    return 5;
}
)";

const char* builtin_script = R"(
fn main() {
    let failures = 0;
    try {
        let xs = [];
        let first = xs[0];
    } catch (e) {
        if (error_is(e) != 1) { failures += 1; }
        if (index_of(error_message(e), "index out of range") < 0) { failures += 2; }
    }
    try {
        assert(0);
    } catch (e) {
        if (error_kind(e) != "assert") { failures += 4; }
    }
    try {
        error_message(map());
    } catch (e) {
        if (error_kind(e) != "type") { failures += 8; }
        if (error_name(e) != "error_message") { failures += 16; }
    }
    let plain = map();
    set(plain, "message", "not an error");
    if (error_is(plain) != 0) { failures += 32; }
    return failures;
}
)";

const char* make_script = R"(
fn main() {
    let e = error_make("bad input", "value", "parser", 42);
    if (error_is(e) != 1) { return 1; }
    if (error_message(e) != "bad input") { return 2; }
    if (error_kind(e) != "value") { return 3; }
    if (error_name(e) != "parser") { return 4; }
    if (error_code(e) != 42) { return 5; }
    if (error_pc(e) < 0) { return 6; }
    if (len(error_trace(e)) != 0) { return 7; }

    let short = error_make("short");
    if (error_kind(short) != "user") { return 8; }
    if (error_name(short) != "user") { return 9; }
    if (error_code(short) != 0) { return 10; }

    try {
        throw short;
    } catch (caught) {
        if (caught != short) { return 11; }
        if (error_message(caught) != "short") { return 12; }
    }
    return 0;
}
)";

} // namespace

void test_native_error_objects() {
    require_eq(eval_int(make_script), 0, "error_make builds inspectable maps");

    // defaults are documented by behaviour, not by a constructor the language
    // cannot see: one argument is enough and produces a user error
    require_eq(eval_int(R"(
fn main() {
    return error_code(error_make("only a message"));
}
)"), 0, "error_make defaults");
}

void test_native_error_capture() {
    require_eq(eval_int(trace_script), 0,
               "native errors carry native name, errno and trace");
    require_eq(eval_int(module_script), 0,
               "json, regex and compression errors use one channel");
    require_eq(eval_int(rethrow_script), 0,
               "a caught native error can be rethrown");
    require_eq(eval_int(builtin_script), 0,
               "builtin and type errors are catchable too");
}

void test_native_error_uncaught() {
    caught_error native = eval_error(R"(
fn main() {
    fs_read_bytes("/virex/definitely/missing");
}
)");
    require(native.message.rfind("uncaught os error", 0) == 0,
            "uncaught native error says what it is");
    require(native.message.find("fs_read_bytes") != std::string::npos,
            "uncaught native error names the native");
    require(native.kind == "os", "uncaught error keeps its kind");
    require(native.name == "fs_read_bytes", "uncaught error keeps its name");
    require_eq(native.code, ENOENT, "uncaught error keeps errno");

    // language throws still use the wording the exception tests rely on
    caught_error thrown = eval_error(R"(
fn main() {
    throw "boom";
}
)");
    require(thrown.message.rfind("uncaught exception:", 0) == 0,
            "language throw keeps the exception wording");
    require(thrown.kind == "exception", "language throw is classified");

    caught_error assertion = eval_error(R"(
fn main() {
    assert(0);
}
)");
    require(assertion.message.rfind("uncaught assert error", 0) == 0,
            "uncaught assertion is described by category");
    require(assertion.kind == "assert", "assertion keeps its kind");
}
