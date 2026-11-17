#include "test_harness.h"

#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "lang/lang.h"
#include "stdlib/native/http/url.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <cctype>
#include <cstring>
#include <functional>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {

std::string eval_output(const std::string& src) {
    virex::program p = virex::compile_language(src, "httptest");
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

std::int64_t eval_int(const std::string& src) {
    virex::program p = virex::compile_language(src, "httptest");
    virex::heap h(1 << 20);
    virex::vm_options o;
    o.jit = false;
    o.gc_threshold = 4096;
    virex::vm m(p, h, o);
    virex::value v = m.run();
    require(virex::is_int(v), "expected an int result");
    return virex::int_of(v);
}

bool run_fails(const std::string& src) {
    try {
        (void)eval_int(src);
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

void serve_all(int fd, const std::string& text) {
    std::size_t sent = 0;
    while (sent < text.size()) {
        ssize_t n = ::send(fd, text.data() + sent, text.size() - sent,
                           MSG_NOSIGNAL);
        if (n <= 0) {
            return;
        }
        sent += static_cast<std::size_t>(n);
    }
}

std::string read_request(int fd) {
    std::string raw;
    char buffer[4096];
    std::size_t header_end = std::string::npos;
    std::size_t skip = 0;
    while (header_end == std::string::npos) {
        ssize_t n = ::recv(fd, buffer, sizeof(buffer), 0);
        if (n <= 0) {
            return raw;
        }
        raw.append(buffer, static_cast<std::size_t>(n));
        header_end = raw.find("\r\n\r\n");
        skip = 4;
        if (header_end == std::string::npos) {
            header_end = raw.find("\n\n");
            skip = 2;
        }
        if (raw.size() > 256 * 1024) {
            return raw;
        }
    }

    std::size_t body_at = header_end + skip;
    std::size_t content_length = 0;
    std::string lower = raw.substr(0, header_end);
    for (char& c : lower) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    const std::string key = "content-length:";
    const std::size_t at = lower.find(key);
    if (at != std::string::npos) {
        std::size_t i = at + key.size();
        while (i < lower.size() && (lower[i] == ' ' || lower[i] == '\t')) {
            ++i;
        }
        while (i < lower.size() && std::isdigit(static_cast<unsigned char>(
                                       lower[i]))) {
            content_length = content_length * 10 +
                             static_cast<std::size_t>(lower[i] - '0');
            ++i;
        }
    }

    while (raw.size() - body_at < content_length) {
        ssize_t n = ::recv(fd, buffer, sizeof(buffer), 0);
        if (n <= 0) {
            break;
        }
        raw.append(buffer, static_cast<std::size_t>(n));
    }
    return raw;
}

struct thread_joiner {
    std::thread& thread;
    ~thread_joiner() {
        if (thread.joinable()) {
            thread.join();
        }
    }
};

using responder = std::function<std::string(std::size_t, const std::string&)>;

// a loopback http server that answers a fixed number of connections with a
// caller supplied response. the test never reaches the network.
class loopback_server {
public:
    loopback_server(std::size_t connections, responder fn) {
        int fd = ::socket(AF_INET, SOCK_STREAM, 0);
        require(fd >= 0, "http test listener");
        int one = 1;
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = 0;
        require(::bind(fd, reinterpret_cast<sockaddr*>(&address),
                       sizeof(address)) == 0,
                "bind http test listener");
        require(::listen(fd, 8) == 0, "listen http test listener");
        socklen_t length = sizeof(address);
        require(::getsockname(fd, reinterpret_cast<sockaddr*>(&address),
                              &length) == 0,
                "http test listener port");
        port_ = ntohs(address.sin_port);
        timeval tv{4, 0};
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        thread_ = std::thread([fd, connections, fn] {
            for (std::size_t i = 0; i < connections; ++i) {
                int client = ::accept(fd, nullptr, nullptr);
                if (client < 0) {
                    break;
                }
                timeval client_timeout{4, 0};
                setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &client_timeout,
                           sizeof(client_timeout));
                std::string request = read_request(client);
                std::string response = fn(i, request);
                serve_all(client, response);
                ::close(client);
            }
            ::close(fd);
        });
    }

    ~loopback_server() {
        if (thread_.joinable()) {
            thread_.join();
        }
    }

    int port() const { return port_; }

private:
    int port_ = 0;
    std::thread thread_;
};

} // namespace

void test_native_http() {
    {
        loopback_server server(1, [](std::size_t, const std::string&) {
            return std::string(
                "HTTP/1.0 200 OK\r\n"
                "Content-Type: text/plain\r\n"
                "X-Test: yes\r\n"
                "Content-Length: 5\r\n"
                "\r\n"
                "hello");
        });
        const std::string url =
            "http://127.0.0.1:" + std::to_string(server.port()) + "/x?y=1";
        require_str(eval_output(
                        "fn main() {\n"
                        "  let r = http.get(\"" + url + "\");\n"
                        "  println(get(r, \"status\"));\n"
                        "  println(get(r, \"ok\"));\n"
                        "  println(get(r, \"body\"));\n"
                        "  println(get(get(r, \"headers\"), \"content-type\"));\n"
                        "  println(get(get(r, \"headers\"), \"x-test\"));\n"
                        "  println(get(r, \"url\"));\n"
                        "}\n"),
                    "200\n1\nhello\ntext/plain\nyes\n" + url + "\n",
                    "http_get returns status, headers, and body");
    }

    {
        loopback_server server(1, [](std::size_t, const std::string& request) {
            return "HTTP/1.0 201 Created\r\nContent-Length: " +
                   std::to_string(request.size()) + "\r\n\r\n" + request;
        });
        const std::string url =
            "http://127.0.0.1:" + std::to_string(server.port()) +
            "/submit?q=1";
        require_str(eval_output(
                        "fn main() {\n"
                        "  let h = map();\n"
                        "  set(h, \"X-Client\", \"virex\");\n"
                        "  let r = http.request(\"POST\", \"" + url +
                        "\", h, \"hello body\");\n"
                        "  println(get(r, \"status\"));\n"
                        "  println(get(r, \"ok\"));\n"
                        "  println(contains(get(r, \"body\"), \"X-Client: virex\"));\n"
                        "  println(contains(get(r, \"body\"), \"hello body\"));\n"
                        "}\n"),
                    "201\n1\n1\n1\n",
                    "http_request sends method, headers, and body");
    }

    {
        loopback_server server(1, [](std::size_t, const std::string&) {
            return std::string(
                "HTTP/1.0 200 OK\r\n"
                "Transfer-Encoding: chunked\r\n"
                "\r\n"
                "5\r\nhello\r\n"
                "6\r\n world\r\n"
                "0\r\n\r\n");
        });
        const std::string url =
            "http://127.0.0.1:" + std::to_string(server.port()) + "/chunked";
        require_str(eval_output(
                        "fn main() {\n"
                        "  println(get(http.get(\"" + url + "\"), \"body\"));\n"
                        "}\n"),
                    "hello world\n", "chunked responses are decoded");
    }

    {
        loopback_server server(2, [](std::size_t index,
                                     const std::string&) {
            if (index == 0) {
                return std::string(
                    "HTTP/1.0 302 Found\r\n"
                    "Location: /final\r\n"
                    "Content-Length: 0\r\n"
                    "\r\n");
            }
            return std::string(
                "HTTP/1.0 200 OK\r\nContent-Length: 4\r\n\r\ndone");
        });
        const std::string base =
            "http://127.0.0.1:" + std::to_string(server.port());
        require_str(eval_output(
                        "fn main() {\n"
                        "  let r = http.get(\"" + base + "/start\");\n"
                        "  println(get(r, \"body\"));\n"
                        "  println(get(r, \"status\"));\n"
                        "  println(get(r, \"url\"));\n"
                        "}\n"),
                    "done\n200\n" + base + "/final\n",
                    "relative redirects are followed");
    }

    {
        loopback_server server(1, [](std::size_t, const std::string&) {
            return std::string(
                "HTTP/1.0 404 Not Found\r\nContent-Length: 2\r\n\r\nno");
        });
        const std::string url =
            "http://127.0.0.1:" + std::to_string(server.port()) + "/missing";
        require_eq(eval_int(
                       "fn main() {\n"
                       "  let r = http.get(\"" + url + "\");\n"
                       "  return get(r, \"status\") == 404 && get(r, \"ok\") == 0;\n"
                       "}\n"),
                   1, "a non 2xx response is a normal result");
    }

    require(run_fails("fn main() { http_get(\"https://example.com/\"); }\n"),
            "https is rejected with a clear error");
    require(run_fails("fn main() { http_get(\"ftp://example.com/\"); }\n"),
            "unknown schemes are rejected");
    require(run_fails("fn main() { http_get(\"http://\"); }\n"),
            "a url without a host is rejected");

    // request lines and headers are assembled from the url, so a control byte
    // in any component would allow header injection or request smuggling.
    {
        virex::httpx::url_parts parts;
        std::string error;
        require(!virex::httpx::parse_url(
                    "http://127.0.0.1/a\r\nX-Injected: yes\r\n\r\n"
                    "GET /smuggled HTTP/1.0\r\nHost: victim\r\n\r\n",
                    parts, error),
                "control bytes in the target are rejected");
        require(error.find("control") != std::string::npos,
                "the control byte error is explicit");
        require(!virex::httpx::parse_url(
                    "http://127.0.0.1\r\nX-Evil: 1/", parts, error),
                "control bytes in the host are rejected");
        require(!virex::httpx::parse_url(
                    "http://127.0.0.1/?q=a\nb", parts, error),
                "control bytes in the query are rejected");
        require(virex::httpx::parse_url("http://127.0.0.1/ok?x=1", parts, error),
                "a normal url still parses");
    }
}
