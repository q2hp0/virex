// how did we get here
#include "test_harness.h"

// tests left the chat
#include "collections/hash/value_hash.h"
#include "collections/map/map_index.h"
#include "gc/heap/heap.h"

// undefined behavior
#include <vector>

void test_map_index() {
    using namespace virex;

    require_eq(map_index::capacity_for(0), 8, "empty capacity");
    require_eq(map_index::capacity_for(5), 8, "five fits in eight");
    require_eq(map_index::capacity_for(6), 16, "six grows to sixteen");
    require_eq(map_index::capacity_for(20), 32, "twenty grows to thirty two");
    require(!map_index::needs_growth(4, 8), "four of eight is fine");
    require(map_index::needs_growth(5, 8), "five of eight grows");

    heap h(1 << 20);
    std::vector<value> keys = {make_int(10), make_int(20), make_int(30)};
    std::vector<value> values = {make_int(100), make_int(200), make_int(300)};
    std::vector<value> items;
    for (std::size_t i = 0; i < keys.size(); ++i) {
        items.push_back(keys[i]);
        items.push_back(values[i]);
    }

    const std::uint32_t capacity = map_index::capacity_for(3);
    std::vector<std::uint32_t> slots(capacity, map_index::empty);
    for (std::uint32_t p = 0; p < keys.size(); ++p) {
        std::uint32_t slot = map_index::insertion_slot(slots.data(), capacity,
                                                       keys[p]);
        require(slot != map_index::tombstone, "insert has a slot");
        slots[slot] = p + 1;
    }
    for (std::uint32_t p = 0; p < keys.size(); ++p) {
        map_index::probe_result found = map_index::probe(
            slots.data(), capacity, items.data(), 3, keys[p], h);
        require(found.found, "probe finds inserted key");
        require_eq(static_cast<std::int64_t>(found.pair), p, "probe pair");
    }

    map_index::probe_result missing = map_index::probe(
        slots.data(), capacity, items.data(), 3, make_int(99), h);
    require(!missing.found, "probe rejects missing key");
    require(missing.slot != map_index::tombstone, "missing key leaves a slot");

    // tombstones are skipped but still give the next insert a home
    map_index::probe_result first = map_index::probe(
        slots.data(), capacity, items.data(), 3, keys[0], h);
    slots[first.slot] = map_index::tombstone;
    map_index::probe_result after = map_index::probe(
        slots.data(), capacity, items.data(), 3, keys[1], h);
    require(after.found, "probe crosses tombstone");
    std::uint32_t reused = map_index::insertion_slot(slots.data(), capacity,
                                                     keys[0]);
    require_eq(static_cast<std::int64_t>(reused),
               static_cast<std::int64_t>(first.slot), "tombstone reused");

    // rebuild drops tombstones and restores a compact index
    map_index::rebuild(slots.data(), capacity, items.data(), 3, h);
    std::uint32_t tombstones = 0;
    for (std::uint32_t slot : slots) {
        if (slot == map_index::tombstone) {
            ++tombstones;
        }
    }
    require_eq(static_cast<std::int64_t>(tombstones), 0, "rebuild clears tombstones");

    // keys sharing the low hash bits still separate under linear probing
    std::vector<value> colliding;
    for (std::int64_t i = 0; i < 5000 && colliding.size() < 4; ++i) {
        value key = make_int(i);
        if (hash_value(key) % 8 == 3) {
            colliding.push_back(key);
        }
    }
    require_eq(static_cast<std::int64_t>(colliding.size()), 4,
               "found colliding keys");
    std::vector<value> collision_items;
    for (std::size_t i = 0; i < colliding.size(); ++i) {
        collision_items.push_back(colliding[i]);
        collision_items.push_back(make_int(static_cast<std::int64_t>(i)));
    }
    std::vector<std::uint32_t> collision_slots(8, map_index::empty);
    for (std::uint32_t p = 0; p < colliding.size(); ++p) {
        std::uint32_t slot = map_index::insertion_slot(
            collision_slots.data(), 8, colliding[p]);
        collision_slots[slot] = p + 1;
    }
    for (std::uint32_t p = 0; p < colliding.size(); ++p) {
        map_index::probe_result found = map_index::probe(
            collision_slots.data(), 8, collision_items.data(), 4,
            colliding[p], h);
        require(found.found, "collision probe finds key");
        require_eq(static_cast<std::int64_t>(found.pair), p, "collision pair");
    }
    std::uint32_t located = map_index::locate_pair(
        collision_slots.data(), 8, colliding[2], 2);
    require(located != map_index::tombstone, "locate pair finds slot");
    require_eq(static_cast<std::int64_t>(collision_slots[located]), 3,
               "locate pair points at the pair");

    h.collect(nullptr, 0, nullptr, 0);
    require(h.validate(), "index heap validates");
}
