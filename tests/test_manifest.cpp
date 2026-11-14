#include "test_harness.h"

#include "module/manifest.h"

void test_manifest() {
    using namespace virex;

    vxc_module a;
    a.name = "mod_a";
    a.code = {1, 2, 3};

    vxc_module b;
    b.name = "mod_b";
    b.code = {4, 5};

    manifest m;
    // paths are kept verbatim; nothing here checks whether the files actually exist
    m.add(a, "/tmp/mod_a.vxc");
    m.add(b, "/tmp/mod_b.vxc");

    require_eq(static_cast<std::int64_t>(m.size()), 2, "two entries added");
    require_str(m.at(0).name, "mod_a", "first entry name");
    require_eq(static_cast<std::int64_t>(m.at(1).code_bytes), 2, "second entry code size");

    std::string json = m.to_json();
    require(json.find("mod_a") != std::string::npos, "json mentions mod_a");
    require(json.find("modules") != std::string::npos, "json has modules key");
}
