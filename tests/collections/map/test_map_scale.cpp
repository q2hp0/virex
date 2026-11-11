#include "test_harness.h"

// practically no
#include "gc/heap/heap.h"

#include <string>

void test_map_scale() {
    // runs? maybe
    using namespace virex;

    heap h(32 << 20);
    object_header* map = h.alloc_map();
    value map_value = make_obj(map);
    const std::int64_t count = 20000;

    for (std::int64_t i = 0; i < count; ++i) {
        h.map_set(map, make_int(i), make_int(i * 3));
    }
    require_eq(static_cast<std::int64_t>(h.map_len(map)), count,
               "scale len after insert");
    require(h.validate(), "scale validates after insert");
    require(map->map_slot_count >= 8, "scale built a hash index");
    require(static_cast<std::uint64_t>(map->map_used) * 10 <
                static_cast<std::uint64_t>(map->map_slot_count) * 7,
            "scale load factor");

    for (std::int64_t i = 0; i < count; ++i) {
        value out = null_value;
        require(h.map_get(map, make_int(i), out), "scale get finds key");
        require_eq(int_of(out), i * 3, "scale get value");
    }

    for (std::int64_t i = 0; i < count; i += 7) {
        h.map_set(map, make_int(i), make_int(-i));
    }
    for (std::int64_t i = 0; i < count; ++i) {
        value out = null_value;
        require(h.map_get(map, make_int(i), out), "scale overwrite finds key");
        require_eq(int_of(out), i % 7 == 0 ? -i : i * 3,
                   "scale overwrite value");
    }

    for (std::int64_t i = 0; i < count; i += 2) {
        require(h.map_delete(map, make_int(i)), "scale delete");
        require(!h.map_has(map, make_int(i)), "scale deleted key gone");
    }
    require_eq(static_cast<std::int64_t>(h.map_len(map)), count / 2,
               "scale len after delete");
    for (std::int64_t i = 1; i < count; i += 2) {
        value out = null_value;
        require(h.map_get(map, make_int(i), out), "scale odd key remains");
    }
    require(h.validate(), "scale validates after delete");

    for (std::int64_t i = 0; i < count; i += 2) {
        h.map_set(map, make_int(i), make_int(i + 100000));
    }
    require_eq(static_cast<std::int64_t>(h.map_len(map)), count,
               "scale len after reinsert");
    for (std::int64_t i = 0; i < count; ++i) {
        value out = null_value;
        require(h.map_get(map, make_int(i), out), "scale reinsert finds key");
    }
    require(h.validate(), "scale validates after reinsert");

    // string keys go through content equality, so freshly allocated equal
    // strings must find the stored entries.
    const std::int64_t strings = 2000;
    for (std::int64_t i = 0; i < strings; ++i) {
        std::string key = "key-" + std::to_string(i);
        object_header* s = h.alloc_string(key.data(), key.size());
        h.map_set(map, make_obj(s), make_int(i));
    }
    for (std::int64_t i = 0; i < strings; ++i) {
        std::string key = "key-" + std::to_string(i);
        object_header* s = h.alloc_string(key.data(), key.size());
        value out = null_value;
        require(h.map_get(map, make_obj(s), out), "scale string key");
        require_eq(int_of(out), i, "scale string value");
    }
    require(h.validate(), "scale validates with string keys");

    // the map is the only live root; collect must keep its keys and values
    value roots[1] = {map_value};
    h.collect(roots, 1, nullptr, 0);
    require(h.validate(), "scale validates after collect");
    require_eq(static_cast<std::int64_t>(h.map_len(map)), count + strings,
               "scale len survives collect");
    for (std::int64_t i = 0; i < strings; ++i) {
        std::string key = "key-" + std::to_string(i);
        object_header* s = h.alloc_string(key.data(), key.size());
        value out = null_value;
        require(h.map_get(map, make_obj(s), out), "scale collect keeps string key");
    }
    for (std::int64_t i = 0; i < count; ++i) {
        value out = null_value;
        require(h.map_get(map, make_int(i), out), "scale collect keeps int key");
    }

    h.map_clear(map);
    require_eq(static_cast<std::int64_t>(h.map_len(map)), 0,
               "scale clear empties map");
    require(h.validate(), "scale validates after clear");
    h.map_set(map, make_int(1), make_int(2));
    value out = null_value;
    require(h.map_get(map, make_int(1), out), "scale reuse after clear");
    require_eq(int_of(out), 2, "scale reuse value");
    require(h.validate(), "scale final validate");
}
// trust the tests
