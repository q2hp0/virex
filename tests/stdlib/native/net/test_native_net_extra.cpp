#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_native_net_extra() {
    require_eq(
        native_test::eval_int(
            "fn main() {\n"
            "  let pair = net_unix_pair();\n"
            "  let a = pair[0];\n"
            "  let b = pair[1];\n"
            "  net_write(a, \"ping\");\n"
            "  let got = net_read(b, 4);\n"
            "  net_recv_timeout(a, 500);\n"
            "  net_send_timeout(a, 500);\n"
            "  let knobs = net_socket_type(a) == \"stream\" && net_fd(a) >= 0 &&\n"
            "              net_is_open(a) == 1 && net_recv_buffer(a) > 0 &&\n"
            "              net_send_buffer(a) > 0 && net_error(a) == 0;\n"
            "  net_shutdown(a, \"write\");\n"
            "  net_close(a);\n"
            "  let closed = net_is_open(a) == 0;\n"
            "  net_close(b);\n"
            "  return got == \"ping\" && knobs && closed;\n"
            "}\n"),
        1, "socket options and lifecycle work on a local pair");

    require_eq(
        native_test::eval_int(
            "fn main() {\n"
            "  let listener = net_listen(\"127.0.0.1\", 0);\n"
            "  let client = net_connect(\"127.0.0.1\", net_port(listener));\n"
            "  let server = net_accept(listener);\n"
            "  net_nodelay(client, 1);\n"
            "  net_keepalive(client, 1);\n"
            "  net_reuseaddr(listener, 1);\n"
            "  net_keepalive(server, 0);\n"
            "  let kinds = net_socket_type(listener) == \"listener\" &&\n"
            "              net_socket_type(client) == \"stream\";\n"
            "  net_close(client);\n"
            "  net_close(server);\n"
            "  net_close(listener);\n"
            "  return kinds;\n"
            "}\n"),
        1, "tcp options apply to listener and connected sockets");

    require_eq(
        native_test::eval_int(
            "fn main() {\n"
            "  let dir = fs_temp_dir();\n"
            "  let path = dir + \"/sock\";\n"
            "  let listener = net_unix_listen(path);\n"
            "  let client = net_unix_connect(path);\n"
            "  let server = net_accept(listener);\n"
            "  net_write(client, \"unix\");\n"
            "  let got = net_read(server, 4);\n"
            "  let named = net_unix_address(listener) == path;\n"
            "  net_close(client);\n"
            "  net_close(server);\n"
            "  net_close(listener);\n"
            "  fs_remove(path);\n"
            "  fs_remove_all(dir);\n"
            "  return got == \"unix\" && named;\n"
            "}\n"),
        1, "unix domain sockets connect through a path");

    require_eq(
        native_test::eval_int(
            "fn main() {\n"
            "  let interfaces = net_interfaces();\n"
            "  let named = len(interfaces) > 0 && get(interfaces[0], \"name\") != \"\";\n"
            "  let http = net_service_port(\"http\", \"tcp\");\n"
            "  let secure = net_service_name(443, \"tcp\");\n"
            "  let missing = net_service_port(\"no-such-service-xyz\");\n"
            "  return named && http == 80 && secure == \"https\" && missing == null;\n"
            "}\n"),
        1, "interface and service lookups answer from the host");

    require(native_test::run_fails("fn main() { net_shutdown(999999, \"both\"); }\n"),
            "shutdown rejects an unknown handle");
    require(native_test::run_fails("fn main() { net_recv_timeout(999999, 1); }\n"),
            "timeouts reject an unknown handle");
}
