#include "test_harness.h"

#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "lang/lang.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstring>
#include <sstream>
#include <string>
#include <thread>

namespace {

std::string eval_output(const std::string& src) {
    virex::program p = virex::compile_language(src, "nettest");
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
    virex::program p = virex::compile_language(src, "nettest");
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

// a thread that is still joinable at scope exit would call terminate on the way
// out of a failed check, which hides the actual failure.
struct thread_joiner {
    std::thread& thread;
    ~thread_joiner() {
        if (thread.joinable()) {
            thread.join();
        }
    }
};

int bind_loopback(int type, int& port) {
    int fd = ::socket(AF_INET, type, 0);
    require(fd >= 0, "socket for test peer");
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = 0;
    require(::bind(fd, reinterpret_cast<sockaddr*>(&address),
                   sizeof(address)) == 0,
            "bind the test peer");
    if (type == SOCK_STREAM) {
        require(::listen(fd, 8) == 0, "listen on the test peer");
        // a failed vm start must not leave this accept parked forever.
        timeval tv{4, 0};
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    }
    socklen_t length = sizeof(address);
    require(::getsockname(fd, reinterpret_cast<sockaddr*>(&address), &length) ==
                0,
            "read the test peer port");
    port = ntohs(address.sin_port);
    return fd;
}

std::string read_line(int fd) {
    std::string line;
    char c = 0;
    while (true) {
        ssize_t got = ::recv(fd, &c, 1, 0);
        if (got <= 0) {
            return line;
        }
        if (c == '\n') {
            return line;
        }
        if (c != '\r') {
            line.push_back(c);
        }
    }
}

int connect_loopback(int port) {
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        return -1;
    }
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(static_cast<std::uint16_t>(port));
    if (::connect(fd, reinterpret_cast<sockaddr*>(&address),
                  sizeof(address)) != 0) {
        ::close(fd);
        return -1;
    }
    return fd;
}

// a client that races the vm binding a port. it retries instead of assuming
// either side won the startup sprint.
int connect_retry(int port) {
    for (int attempt = 0; attempt < 400; ++attempt) {
        int fd = connect_loopback(port);
        if (fd >= 0) {
            return fd;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return -1;
}

} // namespace

void test_native_net() {
    // the vm is the client here, and the c++ peer owns the listener. it reads
    // one line, answers, and closes so the next read lands on eof.
    {
        int port = 0;
        int listener = bind_loopback(SOCK_STREAM, port);
        std::thread peer([listener] {
            int client = ::accept(listener, nullptr, nullptr);
            if (client >= 0) {
                (void)read_line(client);
                const char reply[] = "pong\n";
                (void)::send(client, reply, sizeof(reply) - 1, MSG_NOSIGNAL);
                ::close(client);
            }
            ::close(listener);
        });
        thread_joiner join_peer{peer};

        const std::string src =
            "fn main() {\n"
            "  let s = net.connect(\"127.0.0.1\", " + std::to_string(port) +
            ");\n"
            "  print(net.write(s, \"ping\\n\"));\n"
            "  print(net.read_line(s));\n"
            "  print(net.read(s, 8) == null);\n"
            "  print(net.port(s) > 0);\n"
            "  net.close(s);\n"
            "}\n";
        require_str(eval_output(src), "5\npong\n1\n1\n",
                    "tcp client writes, reads a line, and sees eof");
        peer.join();
    }

    // the vm owns the listener this time. a c++ client connects, and accept,
    // peer, and port all have to agree on what happened.
    {
        int probe = 0;
        int probe_fd = bind_loopback(SOCK_STREAM, probe);
        ::close(probe_fd);

        std::atomic<int> client_result{-1};
        std::atomic<int> peer_ok{0};
        std::thread client([probe, &client_result, &peer_ok] {
            int fd = connect_retry(probe);
            client_result = fd;
            if (fd < 0) {
                return;
            }
            const char hello[] = "ping\n";
            (void)::send(fd, hello, sizeof(hello) - 1, MSG_NOSIGNAL);
            std::string line = read_line(fd);
            peer_ok = line == "pong" ? 1 : 0;
            ::close(fd);
        });
        thread_joiner join_client{client};

        const std::string src =
            "fn main() {\n"
            "  let l = net.listen(\"127.0.0.1\", " + std::to_string(probe) +
            ");\n"
            "  net.set_timeout(l, 4000);\n"
            "  let c = net.accept(l);\n"
            "  print(net.read_line(c));\n"
            "  net.write(c, \"pong\\n\");\n"
            "  let p = net.peer(c);\n"
            "  print(p[1] > 0);\n"
            "  net.close(c);\n"
            "  net.close(l);\n"
            "}\n";
        require_str(eval_output(src), "ping\n1\n",
                    "tcp listener accepts and answers a peer");
        client.join();
        require(client_result.load() >= 0, "the test client connected");
        require_eq(peer_ok.load(), 1, "the test client read the reply");
    }

    // ephemeral binds and address introspection, without needing a peer.
    require_str(eval_output(
        "fn main() {\n"
        "  let l = net.listen(\"127.0.0.1\", 0);\n"
        "  print(net.port(l) > 0);\n"
        "  print(net.local(l)[0]);\n"
        "  net.close(l);\n"
        "}\n"),
        "1\n127.0.0.1\n", "listen on port zero reports the chosen port");

    // udp keeps its own kind of socket and returns the sender as a triple.
    {
        int port = 0;
        int peer = bind_loopback(SOCK_DGRAM, port);
        std::thread server([peer] {
            sockaddr_storage from{};
            socklen_t length = sizeof(from);
            char buffer[64];
            ssize_t got = ::recvfrom(peer, buffer, sizeof(buffer), 0,
                                     reinterpret_cast<sockaddr*>(&from),
                                     &length);
            if (got > 0) {
                const char reply[] = "pong";
                (void)::sendto(peer, reply, sizeof(reply) - 1, 0,
                               reinterpret_cast<sockaddr*>(&from), length);
            }
            ::close(peer);
        });
        thread_joiner join_server{server};

        const std::string src =
            "fn main() {\n"
            "  let u = net.udp(\"127.0.0.1\", 0);\n"
            "  net.set_timeout(u, 4000);\n"
            "  print(net.send_to(u, \"127.0.0.1\", " + std::to_string(port) +
            ", \"ping\"));\n"
            "  let r = net.recv_from(u, 64);\n"
            "  print(r[0]);\n"
            "  print(r[1]);\n"
            "  print(r[2] == " + std::to_string(port) + ");\n"
            "  net.close(u);\n"
            "}\n";
        require_str(eval_output(src), "4\npong\n127.0.0.1\n1\n",
                    "udp sends and receives a datagram");
        server.join();
    }

    // namespace sugar has to land on the same natives as the flat names.
    require_str(eval_output(
        "fn main() {\n"
        "  print(path.join(\"a\", \"b\"));\n"
        "  print(json.encode(5));\n"
        "  print(net.resolve(\"127.0.0.1\")[0]);\n"
        "  let lookup = net.resolve;\n"
        "  print(lookup(\"127.0.0.1\")[0]);\n"
        "}\n"),
        "a/b\n5\n127.0.0.1\n127.0.0.1\n",
        "namespaced calls map onto native names");

    require_eq(eval_int(
                   "fn main() { return len(net_resolve(\"127.0.0.1\")) > 0; }\n"),
               1, "net_resolve accepts a numeric host");

    // a read timeout is an error, not a null. the peer accepts and then sits
    // on the connection long enough for the timeout to win.
    {
        int port = 0;
        int listener = bind_loopback(SOCK_STREAM, port);
        std::thread peer([listener] {
            int client = ::accept(listener, nullptr, nullptr);
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
            if (client >= 0) {
                ::close(client);
            }
            ::close(listener);
        });
        thread_joiner join_peer{peer};

        const std::string src =
            "fn main() {\n"
            "  let s = net.connect(\"127.0.0.1\", " + std::to_string(port) +
            ");\n"
            "  net.set_timeout(s, 100);\n"
            "  net.read(s, 4);\n"
            "}\n";
        require(run_fails(src), "a read past the timeout fails");
        peer.join();
    }

    // handles are checked for existence and kind before the syscall.
    require(run_fails("fn main() { net.close(424242); }\n"),
            "closing an unknown handle fails");
    require(run_fails(
                "fn main() {\n"
                "  let u = net.udp(\"127.0.0.1\", 0);\n"
                "  net.close(u);\n"
                "  net.close(u);\n"
                "}\n"),
            "closing twice fails the second time");
    require(run_fails(
                "fn main() {\n"
                "  let l = net.listen(\"127.0.0.1\", 0);\n"
                "  net.read(l, 1);\n"
                "}\n"),
            "reading a listener fails");
    require(run_fails(
                "fn main() {\n"
                "  let s = net.listen(\"127.0.0.1\", 0);\n"
                "  net.send_to(s, \"127.0.0.1\", 9, \"x\");\n"
                "}\n"),
            "sending a datagram from a tcp socket fails");

    // a non blocking listener with an empty queue reports null instead of
    // waiting for a client that may never come.
    require_eq(eval_int(
                   "fn main() {\n"
                   "  let l = net.listen(\"127.0.0.1\", 0);\n"
                   "  net.set_blocking(l, 0);\n"
                   "  let c = net.accept(l);\n"
                   "  net.close(l);\n"
                   "  return c == null;\n"
                   "}\n"),
               1, "net_accept returns null on a non blocking listener");

    // select on a quiet socket should give back two empty lists instead of
    // parking forever.
    require_str(eval_output(
        "fn main() {\n"
        "  let u = net.udp(\"127.0.0.1\", 0);\n"
        "  let r = net.select([u], [], 40);\n"
        "  print(len(r[0]));\n"
        "  print(len(r[1]));\n"
        "  net.close(u);\n"
        "}\n"),
        "0\n0\n", "net_select times out with empty readiness lists");

    // a listener becomes readable once a peer connects, and select reports
    // the very handle that was passed in.
    {
        int probe = 0;
        int probe_fd = bind_loopback(SOCK_STREAM, probe);
        ::close(probe_fd);

        std::thread client([probe] {
            int fd = connect_retry(probe);
            if (fd >= 0) {
                // hold the connection open until the vm has accepted it
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
                ::close(fd);
            }
        });
        thread_joiner join_client{client};

        const std::string src =
            "fn main() {\n"
            "  let l = net.listen(\"127.0.0.1\", " + std::to_string(probe) +
            ");\n"
            "  let r = net.select([l], [], 4000);\n"
            "  print(len(r[0]));\n"
            "  print(r[0][0] == l);\n"
            "  print(len(r[1]));\n"
            "  let c = net.accept(l);\n"
            "  print(c != null);\n"
            "  net.close(c);\n"
            "  net.close(l);\n"
            "}\n";
        require_str(eval_output(src), "1\n1\n0\n1\n",
                    "net_select reports a readable listener");
        client.join();
    }

    // half a line arriving on a non blocking socket is kept for the next
    // call instead of being dropped or turned into a timeout.
    {
        int port = 0;
        int listener = bind_loopback(SOCK_STREAM, port);
        std::thread peer([listener] {
            int client = ::accept(listener, nullptr, nullptr);
            if (client >= 0) {
                const char first[] = "hel";
                (void)::send(client, first, sizeof(first) - 1, MSG_NOSIGNAL);
                std::this_thread::sleep_for(std::chrono::milliseconds(250));
                const char rest[] = "lo\nworld\n";
                (void)::send(client, rest, sizeof(rest) - 1, MSG_NOSIGNAL);
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                ::close(client);
            }
            ::close(listener);
        });
        thread_joiner join_peer{peer};

        const std::string src =
            "fn main() {\n"
            "  let s = net.connect(\"127.0.0.1\", " + std::to_string(port) +
            ");\n"
            "  net.set_blocking(s, 0);\n"
            "  print(net.select([s], [], 4000)[0][0] == s);\n"
            "  print(net.read_line(s) == null);\n"
            "  print(net.available(s));\n"
            "  print(net.select([s], [], 4000)[0][0] == s);\n"
            "  print(net.read_line(s));\n"
            "  print(net.read_line(s));\n"
            "  net.close(s);\n"
            "}\n";
        require_str(eval_output(src), "1\n1\n3\n1\nhello\nworld\n",
                    "a partial line survives a non blocking read");
        peer.join();
    }

    // a non blocking read with nothing queued is null, while a blocking read
    // with the same state is a timeout. the distinction is the whole point.
    {
        int port = 0;
        int listener = bind_loopback(SOCK_STREAM, port);
        std::thread peer([listener] {
            int client = ::accept(listener, nullptr, nullptr);
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            if (client >= 0) {
                ::close(client);
            }
            ::close(listener);
        });
        thread_joiner join_peer{peer};

        const std::string src =
            "fn main() {\n"
            "  let s = net.connect(\"127.0.0.1\", " + std::to_string(port) +
            ");\n"
            "  net.set_blocking(s, 0);\n"
            "  if (net.read(s, 4) != null) { return 1; }\n"
            "  if (net.available(s) != 0) { return 2; }\n"
            "  net.set_blocking(s, 1);\n"
            "  net.set_timeout(s, 100);\n"
            "  net.read(s, 4);\n"
            "}\n";
        require(run_fails(src),
                "a blocking read past the timeout still fails after a "
                "non blocking attempt");
        peer.join();
    }

    require(run_fails(
                "fn main() { net.select([999999], [], 0); }\n"),
            "net_select rejects unknown handles");
    require(run_fails(
                "fn main() { net.select([], [], -2); }\n"),
            "net_select rejects timeouts below minus one");
}
