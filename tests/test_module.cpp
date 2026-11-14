#include "test_harness.h"

#include "module/vxc_format.h"
#include "module/linker.h"
#include <cstdio>
#include <cstdint>

void test_module() {
    using namespace virex;

    vxc_module m;
    m.name = "test_mod";
    m.code = {1, 2, 3, 4, 5};
    m.strings = {"hello", "world"};

    const char* path = "/tmp/virex_test_mod.vxc";
    require(write_vxc(path, m), "write vxc ok");

    vxc_module loaded;
    require(read_vxc(path, loaded), "read vxc ok");
    require_str(loaded.name, "test_mod", "name round trip");
    require_eq(static_cast<std::int64_t>(loaded.code.size()), 5, "code size round trip");
    require_eq(loaded.code[2], 3, "code byte round trip");
    require_eq(static_cast<std::int64_t>(loaded.strings.size()), 2, "string count round trip");
    require_str(loaded.strings[1], "world", "string content round trip");

    std::remove(path);

    vxc_module a;
    a.name = "mod_a";
    a.code = {9, 9};
    vxc_module b;
    b.name = "mod_b";
    b.code = {7, 7, 7};

    linked_image img;
    std::vector<link_error> errors;
    require(link_modules({a, b}, img, errors), "link ok with unique names");
    require_eq(static_cast<std::int64_t>(img.code.size()), 5, "combined code size");

    std::uint32_t off = 0;
    require(img.symbols.get("mod_b", off), "found mod_b symbol");
    require_eq(static_cast<std::int64_t>(off), 2, "mod_b starts after mod_a");

    std::vector<link_error> errors2;
    linked_image img2;
    bool ok = link_modules({a, a}, img2, errors2);
    // duplicate names are rejected instead of silently pointing both at offset zero
    require(!ok, "duplicate module names should fail");
    require(!errors2.empty(), "duplicate produces an error message");
}
