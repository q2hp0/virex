#include "test_harness.h"

#include "lsp/uri.h"

void test_lsp_uri() {
    using namespace virex::lsp;

    require(is_file_uri("file:///tmp/a.vx"), "file uri is recognised");
    require(!is_file_uri("https://example.com/a.vx"),
            "http uri is not a file");
    require_str(uri_to_path("file:///tmp/a.vx"), "/tmp/a.vx",
                "plain file uri");
    require_str(uri_to_path("file:///tmp/with%20space.vx"),
                "/tmp/with space.vx", "percent escapes decode");
    require_str(uri_to_path("file://localhost/tmp/a.vx"), "/tmp/a.vx",
                "localhost is accepted");
    require(uri_to_path("file://remote/tmp/a.vx").empty(),
            "remote hosts are refused");
    require(uri_to_path("https://example.com/a.vx").empty(),
            "non file schemes are refused");
    require(uri_to_path("file:///tmp/bad%zz.vx").empty(),
            "bad percent escapes are refused");

    require_str(path_to_uri("/tmp/a.vx"), "file:///tmp/a.vx", "plain path");
    require_str(path_to_uri("/tmp/a b.vx"), "file:///tmp/a%20b.vx",
                "spaces are encoded");
    require_str(path_to_uri("/tmp/a%20b.vx"), "file:///tmp/a%2520b.vx",
                "percent signs are encoded");
    require_str(path_to_uri("/tmp/\xc3\xa9.vx"),
                "file:///tmp/%C3%A9.vx", "utf-8 bytes are encoded");

    require_str(uri_to_path(path_to_uri("/tmp/with space.vx")),
                "/tmp/with space.vx", "percent round trip");
}
