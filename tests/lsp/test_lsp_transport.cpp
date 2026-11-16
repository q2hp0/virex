#include "test_harness.h"

#include "lsp/transport.h"

#include <sstream>
#include <string>

void test_lsp_transport() {
    using namespace virex::lsp;

    std::ostringstream framed;
    require(write_frame(framed, "{\"a\":1}"), "write frame");
    const std::string bytes = framed.str();
    require(bytes.find("Content-Length: 7\r\n\r\n") == 0,
            "frame has a content length header");
    require(bytes.size() == bytes.find("\r\n\r\n") + 4 + 7,
            "frame body has the declared size");

    std::istringstream input(bytes);
    std::string body;
    std::string error;
    require(read_frame(input, body, error), "read frame");
    require_str(body, "{\"a\":1}", "body round trips");
    require(error.empty(), "no error after a good frame");

    std::istringstream clean_eof;
    require(!read_frame(clean_eof, body, error), "clean eof ends the loop");
    require(error.empty(), "clean eof is not an error");

    std::istringstream lowercase(
        "content-length: 2\r\ncontent-type: application/json\r\n\r\nhi");
    require(read_frame(lowercase, body, error), "header names are case free");
    require_str(body, "hi", "extra headers are ignored");

    std::istringstream missing("Content-Type: text/plain\r\n\r\n{}");
    require(!read_frame(missing, body, error), "missing length is rejected");
    require(!error.empty(), "missing length has an error");

    std::istringstream too_large("Content-Length: 999999999\r\n\r\n");
    require(!read_frame(too_large, body, error), "oversized frame is rejected");
    require(!error.empty(), "oversized frame has an error");

    std::istringstream truncated("Content-Length: 10\r\n\r\nshort");
    require(!read_frame(truncated, body, error), "short body is rejected");
    require(!error.empty(), "short body has an error");

    std::istringstream bad_header("nonsense\r\n\r\n");
    require(!read_frame(bad_header, body, error), "bad header is rejected");
    require(!error.empty(), "bad header has an error");

    std::istringstream empty_body("Content-Length: 0\r\n\r\n");
    require(read_frame(empty_body, body, error), "empty body is allowed");
    require(body.empty(), "empty body stays empty");
}
