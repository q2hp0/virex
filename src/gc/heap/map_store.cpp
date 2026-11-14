#include "gc/heap/heap.h"

#include "collections/hash/value_hash.h"
#include "collections/map/map_index.h"
#include "common/error.h"

#include <cstring>
#include <limits>

namespace virex {

std::uint32_t* heap::alloc_map_slots(std::uint32_t count) {
    if (count == 0) {
        return nullptr;
    }
    if (count > std::numeric_limits<std::size_t>::max() /
                    sizeof(std::uint32_t)) {
        throw allocation_error("map is too large");
    }
    void* raw = allocator_.allocate(static_cast<std::size_t>(count) *
                                    sizeof(std::uint32_t));
    if (raw == nullptr) {
        throw allocation_error("heap exhausted");
    }
    auto* slots = static_cast<std::uint32_t*>(raw);
    // zeroing the slots is the empty state, since a stored pair number is biased
    // by one and zero therefore means nobody lives here
    std::memset(slots, 0, static_cast<std::size_t>(count) *
                              sizeof(std::uint32_t));
    return slots;
}

void heap::map_reindex(object_header* map, std::uint32_t slot_count) {
    if (slot_count == 0) {
        if (map->map_slots != nullptr) {
            bytes_ -= static_cast<std::size_t>(map->map_slot_count) *
                      sizeof(std::uint32_t);
            allocator_.deallocate(map->map_slots);
        }
        map->map_slots = nullptr;
        map->map_slot_count = 0;
        map->map_used = 0;
        return;
    }

    // the replacement index is built before the old one is freed, so a throw in
    // the middle of rebuild leaves the map with its previous index intact
    std::uint32_t* fresh = alloc_map_slots(slot_count);
    map_index::rebuild(fresh, slot_count, map->items, map->length / 2, *this);

    if (map->map_slots != nullptr) {
        bytes_ -= static_cast<std::size_t>(map->map_slot_count) *
                  sizeof(std::uint32_t);
        allocator_.deallocate(map->map_slots);
    }
    map->map_slots = fresh;
    map->map_slot_count = slot_count;
    map->map_used = map->length / 2;
    bytes_ += static_cast<std::size_t>(slot_count) * sizeof(std::uint32_t);
}

void heap::map_ensure_index(object_header* map, std::uint32_t extra_pairs) {
    const std::uint32_t pairs = map->length / 2;
    if (extra_pairs == 0) {
        return;
    }
    if (map->map_slot_count == 0) {
        map_reindex(map, map_index::capacity_for(pairs + extra_pairs));
        return;
    }
    if (!map_index::needs_growth(map->map_used, map->map_slot_count)) {
        return;
    }
    std::uint32_t next = map_index::capacity_for(pairs + extra_pairs);
    if (next < map->map_slot_count) {
        next = map->map_slot_count;
    }
    map_reindex(map, next);
}

bool heap::map_find(const object_header* map, value key,
                    std::size_t& pair_out) const {
    if (map == nullptr || map->kind != obj_kind::map) {
        throw allocation_error("not a map");
    }
    const std::uint32_t pairs = map->length / 2;
    if (pairs == 0) {
        return false;
    }
    if (map->map_slot_count != 0) {
        map_index::probe_result found = map_index::probe(
            map->map_slots, map->map_slot_count, map->items, pairs, key, *this);
        if (!found.found) {
            return false;
        }
        pair_out = found.pair;
        return true;
    }
    // defensive fallback for a map that lost its index; should not happen
    for (std::uint32_t p = 0; p < pairs; ++p) {
        if (key_equal(map->items[2 * p], key, *this)) {
            pair_out = p;
            return true;
        }
    }
    return false;
}

bool heap::map_has(const object_header* map, value key) const {
    std::size_t pair = 0;
    return map_find(map, key, pair);
}

bool heap::map_get(const object_header* map, value key, value& out) const {
    std::size_t pair = 0;
    if (!map_find(map, key, pair)) {
        return false;
    }
    out = map->items[2 * pair + 1];
    return true;
}

void heap::map_set(object_header* map, value key, value v) {
    if (map == nullptr || map->kind != obj_kind::map) {
        throw allocation_error("not a map");
    }

    std::size_t existing = 0;
    if (map_find(map, key, existing)) {
        map->items[2 * existing + 1] = v;
        return;
    }

    map_ensure_index(map, 1);
    if (map->length + 2 > map->capacity) {
        reserve_items(map, static_cast<std::size_t>(map->length) + 2);
    }

    // the earlier find only answered whether the key exists; this probe runs
    // again to get an insertion slot from the freshly grown index
    const std::uint32_t pairs = map->length / 2;
    map_index::probe_result found = map_index::probe(
        map->map_slots, map->map_slot_count, map->items, pairs, key, *this);
    if (found.found) {
        map->items[2 * found.pair + 1] = v;
        return;
    }
    // landing on a tombstone means the index is full of ghosts, so the table is
    // rebuilt rather than pretending the probe found usable room
    if (found.slot == map_index::tombstone) {
        map_reindex(map, map_index::capacity_for(pairs + 1));
        found = map_index::probe(map->map_slots, map->map_slot_count,
                                 map->items, pairs, key, *this);
    }
    if (found.slot == map_index::tombstone) {
        throw allocation_error("map index is full");
    }

    const bool was_empty =
        map->map_slots[found.slot] == map_index::empty;
    map->items[map->length] = key;
    map->items[map->length + 1] = v;
    map->map_slots[found.slot] = pairs + 1;
    if (was_empty) {
        ++map->map_used;
    }
    map->length += 2;
}

bool heap::map_delete(object_header* map, value key) {
    if (map == nullptr || map->kind != obj_kind::map) {
        throw allocation_error("not a map");
    }
    const std::uint32_t pairs = map->length / 2;
    if (pairs == 0) {
        return false;
    }

    std::uint32_t idx = 0;
    std::uint32_t slot = map_index::tombstone;
    if (map->map_slot_count != 0) {
        map_index::probe_result found = map_index::probe(
            map->map_slots, map->map_slot_count, map->items, pairs, key, *this);
        if (!found.found) {
            return false;
        }
        idx = found.pair;
        slot = found.slot;
    } else {
        bool found = false;
        for (std::uint32_t p = 0; p < pairs; ++p) {
            if (key_equal(map->items[2 * p], key, *this)) {
                idx = p;
                found = true;
                break;
            }
        }
        if (!found) {
            return false;
        }
    }

    const std::uint32_t last = pairs - 1;
    if (slot != map_index::tombstone) {
        map->map_slots[slot] = map_index::tombstone;
    }

    // the last pair is copied into the hole, so deletion has to repair the moved
    // key's index entry instead of shifting every pair behind it
    std::uint32_t moved_slot = map_index::tombstone;
    if (idx != last) {
        const value moved_key = map->items[2 * last];
        if (map->map_slot_count != 0) {
            moved_slot = map_index::locate_pair(
                map->map_slots, map->map_slot_count, moved_key, last);
        }
        map->items[2 * idx] = moved_key;
        map->items[2 * idx + 1] = map->items[2 * last + 1];
        if (moved_slot != map_index::tombstone) {
            map->map_slots[moved_slot] = idx + 1;
        }
    }
    map->items[2 * last] = null_value;
    map->items[2 * last + 1] = null_value;
    map->length -= 2;

    if (map->map_slot_count == 0 && map->length != 0) {
        map_reindex(map, map_index::capacity_for(map->length / 2));
    } else if (idx != last &&
               moved_slot == map_index::tombstone &&
               map->map_slot_count != 0) {
        map_reindex(map, map->map_slot_count);
    }
    return true;
}

std::size_t heap::map_len(const object_header* map) const {
    if (map == nullptr || map->kind != obj_kind::map) {
        throw allocation_error("not a map");
    }
    return map->length / 2;
}

void heap::map_clear(object_header* map) {
    if (map == nullptr || map->kind != obj_kind::map) {
        throw allocation_error("not a map");
    }
    for (std::uint32_t i = 0; i < map->length; ++i) {
        map->items[i] = null_value;
    }
    map->length = 0;
    if (map->map_slots != nullptr) {
        std::memset(map->map_slots, 0,
                    static_cast<std::size_t>(map->map_slot_count) *
                        sizeof(std::uint32_t));
    }
    map->map_used = 0;
}

} // namespace virex
