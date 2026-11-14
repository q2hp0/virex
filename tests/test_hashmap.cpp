#include "test_harness.h"

#include "common/hashmap.h"
#include <string>

void test_hashmap() {
    using namespace virex;

    hashmap<std::string, int> m;
    require_eq(static_cast<std::int64_t>(m.size()), 0, "starts empty");

    m.put("a", 1);
    m.put("b", 2);
    m.put("c", 3);
    require_eq(static_cast<std::int64_t>(m.size()), 3, "three entries");

    int out = 0;
    require(m.get("b", out), "has b");
    require_eq(out, 2, "b value");

    m.put("b", 99);
    // overwriting an existing key must not bump the size
    m.get("b", out);
    require_eq(out, 99, "overwrite b");
    require_eq(static_cast<std::int64_t>(m.size()), 3, "still three after overwrite");

    m.erase("a");
    require(!m.has("a"), "a removed");
    require(m.has("c"), "c still there");

    for (int i = 0; i < 200; i++) {
        m.put("key" + std::to_string(i), i);
    }
    int v = 0;
    require(m.get("key150", v), "grew and kept data");
    require_eq(v, 150, "key150 value after growth");
}
