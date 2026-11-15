#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_native_validate() {
    require_str(native_test::eval_output(R"VX(fn main() {
    println(validate_email("user@example.com"));
    println(validate_email("first.last+tag@sub.example.co.uk"));
    println(validate_email("no-at"));
    println(validate_email("@example.com"));
    println(validate_email("a..b@example.com"));
    println(validate_email("a@-example.com"));
    println(validate_email("a@example..com"));
    println(validate_email("a b@example.com"));

    println(validate_domain("example.com"));
    println(validate_domain("sub.example.co.uk"));
    println(validate_domain("localhost"));
    println(validate_domain("xn--bcher-kva.example"));
    println(validate_domain("example.com."));
    println(validate_domain("-bad.com"));
    println(validate_domain("bad-.com"));
    println(validate_domain("exa mple.com"));
    println(validate_domain(".."));

    println(validate_ipv4("127.0.0.1"));
    println(validate_ipv4("255.255.255.255"));
    println(validate_ipv4("0.0.0.0"));
    println(validate_ipv4("256.1.1.1"));
    println(validate_ipv4("1.2.3"));
    println(validate_ipv4("01.2.3.4"));
    println(validate_ipv4("1.2.3.4.5"));
    println(validate_ipv4("a.b.c.d"));

    println(validate_ipv6("::1"));
    println(validate_ipv6("2001:db8::1"));
    println(validate_ipv6("fe80::"));
    println(validate_ipv6("::ffff:192.168.0.1"));
    println(validate_ipv6("1:2:3:4:5:6:7:8"));
    println(validate_ipv6(":::"));
    println(validate_ipv6("1::2::3"));
    println(validate_ipv6("12345::"));
    println(validate_ipv6("gggg::"));
    println(validate_ipv6("1:2:3:4:5:6:7"));
    println(validate_ipv6("1:2:3:4:5:6:7:8:9"));
    println(validate_ipv6("::ffff:999.1.1.1"));
    println(validate_ipv6("1.2.3.4::"));

    println(validate_mac("00:1a:2b:3c:4d:5e"));
    println(validate_mac("AA-BB-CC-DD-EE-FF"));
    println(validate_mac("00:1a:2b:3c:4d:5e:6f:70"));
    println(validate_mac("00:1a:2b:3c:4d"));
    println(validate_mac("00:1a:2b:3c:4d:5g"));
    println(validate_mac("001a.2b3c.4d5e"));
    println(validate_mac("00:1a-2b:3c:4d:5e"));

    println(validate_url("https://example.com"));
    println(validate_url("http://example.com:8080/a?b=1#c"));
    println(validate_url("ftp://files.example.com"));
    println(validate_url("https://[::1]/"));
    println(validate_url("ws://localhost:9000/socket"));
    println(validate_url("http://127.0.0.1:80"));
    println(validate_url("example.com"));
    println(validate_url("http://"));
    println(validate_url("https://exa mple.com"));
    println(validate_url("http://example.com:0"));
    println(validate_url("http://example.com:70000"));
    println(validate_url("gopher://example.com"));
    println(validate_url("http://[::1"));
    println(validate_url("http://example.com:"));
    println(validate_url("http://user@example.com"));

    println(validate_luhn("4532015112830366"));
    println(validate_luhn("79927398713"));
    println(validate_luhn("4532 0151 1283 0366"));
    println(validate_luhn("4532015112830367"));
    println(validate_luhn("1234"));
    println(validate_luhn("abcd"));

    println(validate_iban("GB82WEST12345698765432"));
    println(validate_iban("DE89370400440532013000"));
    println(validate_iban("GB82 WEST 1234 5698 7654 32"));
    println(validate_iban("GB82WEST12345698765431"));
    println(validate_iban("GB8"));
    println(validate_iban("1234WEST12345698765432"));

    println(validate_isbn10("0306406152"));
    println(validate_isbn10("0-306-40615-2"));
    println(validate_isbn10("097522980X"));
    println(validate_isbn10("0306406153"));
    println(validate_isbn13("9780306406157"));
    println(validate_isbn13("978-0-306-40615-7"));
    println(validate_isbn13("9780306406158"));

    println(validate_utf8("hello"));
    println(validate_utf8("caf\xc3\xa9"));
    println(validate_utf8("\xf0\x9f\x98\x80"));
    println(validate_utf8(""));
    println(validate_utf8("\xff"));
    println(validate_utf8("\xc0\xaf"));
    println(validate_utf8("\xed\xa0\x80"));
    println(validate_utf8("\xf5\x80\x80\x80"));
    println(validate_utf8("\xe2\x82"));
}
)VX"),
                "1\n1\n0\n0\n0\n0\n0\n0\n1\n1\n1\n1\n1\n0\n0\n0\n0\n1\n1\n1\n0\n0\n0\n0\n0\n1\n1\n1\n1\n1\n0\n0\n0\n0\n0\n0\n0\n0\n1\n1\n1\n0\n0\n0\n0\n1\n1\n1\n1\n1\n1\n0\n0\n0\n0\n0\n0\n0\n0\n0\n1\n1\n1\n0\n0\n0\n1\n1\n1\n0\n0\n0\n1\n1\n1\n0\n1\n1\n0\n1\n1\n1\n1\n0\n0\n0\n0\n0\n",
                "text, network and checksum validators accept and reject");

    require(native_test::run_fails("fn main() { validate_email(1); }\n"),
            "validate_email expects text");
    require(native_test::run_fails("fn main() { validate_domain(1); }\n"),
            "validate_domain expects text");
    require(native_test::run_fails("fn main() { validate_ipv4(1); }\n"),
            "validate_ipv4 expects text");
    require(native_test::run_fails("fn main() { validate_ipv6(1); }\n"),
            "validate_ipv6 expects text");
    require(native_test::run_fails("fn main() { validate_mac(1); }\n"),
            "validate_mac expects text");
    require(native_test::run_fails("fn main() { validate_url(1); }\n"),
            "validate_url expects text");
    require(native_test::run_fails("fn main() { validate_luhn(1); }\n"),
            "validate_luhn expects text");
    require(native_test::run_fails("fn main() { validate_iban(1); }\n"),
            "validate_iban expects text");
    require(native_test::run_fails("fn main() { validate_isbn10(1); }\n"),
            "validate_isbn10 expects text");
    require(native_test::run_fails("fn main() { validate_isbn13(1); }\n"),
            "validate_isbn13 expects text");
    require(native_test::run_fails("fn main() { validate_utf8(1); }\n"),
            "validate_utf8 expects text");
}
