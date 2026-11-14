#include "test_harness.h"

#include "stdlib/native/eval.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>

namespace {

std::string simple_http_request(int port, const std::string& target) {
    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    require(fd >= 0, "client socket opens");
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<std::uint16_t>(port));
    ::inet_pton(AF_INET, "127.0.0.1", &address.sin_addr);
    require(::connect(fd, reinterpret_cast<sockaddr*>(&address),
                      sizeof(address)) == 0,
            "client connects to the test server");

    const std::string request = "GET " + target +
                                " HTTP/1.0\r\nHost: localhost\r\n"
                                "Connection: close\r\n\r\n";
    require(::send(fd, request.data(), request.size(), 0) ==
                static_cast<ssize_t>(request.size()),
            "client sends the whole request");

    std::string response;
    char buffer[4096];
    for (;;) {
        const ssize_t got = ::recv(fd, buffer, sizeof(buffer), 0);
        if (got <= 0) {
            break;
        }
        response.append(buffer, static_cast<std::size_t>(got));
    }
    ::close(fd);
    return response;
}

} // namespace

void test_native_http_extra() {
    require_str(
        native_test::eval_output(
            "fn main() {\n"
            "  let parts = http_parse_url(\"http://example.com:8080/a/b?x=1&y=2#top\");\n"
            "  println(get(parts, \"host\"));\n"
            "  println(get(parts, \"port\"));\n"
            "  println(get(parts, \"path\"));\n"
            "  println(get(parts, \"query\"));\n"
            "  println(get(parts, \"target\"));\n"
            "  println(get(parts, \"url\"));\n"
            "  let build = map();\n"
            "  set(build, \"host\", \"example.com\");\n"
            "  set(build, \"port\", 8080);\n"
            "  set(build, \"path\", \"/a/b\");\n"
            "  set(build, \"query\", \"x=1\");\n"
            "  println(http_build_url(build));\n"
            "  let query = http_parse_query(\"?name=ada+lovelace&lang=c%2B%2B&empty\");\n"
            "  println(get(query, \"name\"));\n"
            "  println(get(query, \"lang\"));\n"
            "  println(len(get(query, \"empty\")));\n"
            "  let qout = map();\n"
            "  set(qout, \"a\", \"1 2\");\n"
            "  set(qout, \"b\", \"c++\");\n"
            "  println(http_build_query(qout));\n"
            "  println(http_status_text(404));\n"
            "  println(http_status_text(999));\n"
            "}\n"),
        "example.com\n8080\n/a/b\nx=1&y=2\n/a/b?x=1&y=2\n"
        "http://example.com:8080/a/b?x=1&y=2\nhttp://example.com:8080/a/b?x=1\n"
        "ada lovelace\nc++\n0\na=1%202&b=c%2B%2B\nNot Found\nUnknown\n",
        "url and query helpers split and rebuild their parts");

    require_str(
        native_test::eval_output(
            "fn main() {\n"
            "  let headers = map();\n"
            "  set(headers, \"host\", \"example.com\");\n"
            "  let raw = http_build_request(\"GET\", \"/index?q=1\", headers, null);\n"
            "  println(raw);\n"
            "  let request = http_parse_request(raw);\n"
            "  println(get(request, \"method\"));\n"
            "  println(get(request, \"target\"));\n"
            "  println(get(get(request, \"headers\"), \"host\"));\n"
            "  let post = http_build_request(\"POST\", \"/form\", headers, \"body\");\n"
            "  println(get(http_parse_request(post), \"body\"));\n"
            "  let response = http_build_response(200, headers, \"hi\");\n"
            "  let parsed = http_parse_response(response);\n"
            "  println(get(parsed, \"status\"));\n"
            "  println(get(parsed, \"reason\"));\n"
            "  println(get(parsed, \"body\"));\n"
            "}\n"),
        "GET /index?q=1 HTTP/1.0\r\nhost: example.com\r\n\r\n\n"
        "GET\n/index?q=1\nexample.com\nbody\n200\nOK\nhi\n",
        "requests and responses round trip through the parser");

    require(native_test::run_fails(
                "fn main() { http_parse_url(\"https://example.com\"); }\n"),
            "https is refused instead of silently downgraded");
    require(native_test::run_fails(
                "fn main() { let m = map(); http_build_url(m); }\n"),
            "build url requires a host");
    require(native_test::run_fails(
                "fn main() { http_build_response(99, null, \"\"); }\n"),
            "build response rejects an impossible status");

    const std::string port_file =
        (std::filesystem::temp_directory_path() /
         ("virex_http_extra_" + std::to_string(::getpid()) + ".port"))
            .string();
    std::filesystem::remove(port_file);

    std::ostringstream server_out;
    std::exception_ptr server_error;
    std::thread server([&] {
        try {
            server_out << native_test::eval_output(
                "fn main() {\n"
                "  let listener = net_listen(\"127.0.0.1\", 0);\n"
                "  fs_write_bytes(\"" +
                port_file +
                "\", format(\"{}\", net_port(listener)));\n"
                "  let request = http_accept(listener);\n"
                "  let headers = map();\n"
                "  set(headers, \"content-type\", \"text/plain\");\n"
                "  http_respond(get(request, \"handle\"), 200, headers,\n"
                "               get(request, \"method\") + \" \" + get(request, \"path\"));\n"
                "  net_close(listener);\n"
                "}\n");
        } catch (...) {
            server_error = std::current_exception();
        }
    });

    int port = 0;
    for (int attempt = 0; attempt < 500 && port <= 0; ++attempt) {
        if (std::filesystem::exists(port_file)) {
            std::ifstream in(port_file);
            in >> port;
        }
        if (port <= 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }
    if (port <= 0) {
        // a blocked accept cannot be cancelled, so let the process own the
        // thread rather than hanging the test run on join.
        server.detach();
        std::filesystem::remove(port_file);
        require(false, "test server published its port");
    }

    const std::string response = simple_http_request(port, "/hello?x=1");
    server.join();
    if (server_error != nullptr) {
        std::rethrow_exception(server_error);
    }
    std::filesystem::remove(port_file);

    require(response.find("HTTP/1.0 200 OK") != std::string::npos,
            "http_accept hands the client a 200 response");
    require(response.find("content-type: text/plain") != std::string::npos,
            "http_respond writes the headers it was given");
    require(response.find("GET /hello") != std::string::npos,
            "http_accept exposes the method and path");
    require_str(server_out.str(), std::string(),
                "the server script stays quiet on success");
}
