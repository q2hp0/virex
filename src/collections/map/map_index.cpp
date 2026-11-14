#include "collections/map/map_index.h"

#include "collections/hash/value_hash.h"

#include <cstring>
#include <stdexcept>

namespace virex {
namespace map_index {

namespace {

std::uint32_t start_slot(value key, std::uint32_t mask) {
    return hash_value(key) & mask;
}

} // namespace

std::uint32_t capacity_for(std::uint32_t pairs) {
    // doubling stops only when the pairs fit under a 0.7 load factor, so a table
    // can sit half full and still be considered too tight
    std::uint32_t cap = 8;
    while (static_cast<std::uint64_t>(pairs) * 10 >=
           static_cast<std::uint64_t>(cap) * 7) {
        if (cap > 0x40000000u) {
            throw std::length_error("map has too many entries");
        }
        cap *= 2;
    }
    return cap;
}

bool needs_growth(std::uint32_t used, std::uint32_t capacity) {
    return capacity == 0 ||
           (static_cast<std::uint64_t>(used) + 1) * 10 >=
               static_cast<std::uint64_t>(capacity) * 7;
}

probe_result probe(const std::uint32_t* slots, std::uint32_t slot_count,
                   const value* items, std::uint32_t pairs, value key,
                   const heap& h) {
    // A hash gives us a starting point, not an answer; collisions still need an actual equality check.
    // the hash gives us a starting slot, not a guaranteed answer. collisions did not sign a contract.
    // probe until the key is found, an empty slot shows up, or the table says no.
    probe_result out;
    if (slots == nullptr || slot_count == 0) {
        return out;
    }
    const std::uint32_t mask = slot_count - 1;
    const std::uint32_t start = start_slot(key, mask);
    // the first tombstone is remembered but the walk continues, because the key
    // may still be sitting further along the probe chain
    std::uint32_t first_tombstone = tombstone;
    for (std::uint32_t step = 0; step < slot_count; ++step) {
        const std::uint32_t slot = (start + step) & mask;
        const std::uint32_t mark = slots[slot];
        if (mark == empty) {
            out.slot = first_tombstone != tombstone ? first_tombstone : slot;
            return out;
        }
        if (mark == tombstone) {
            if (first_tombstone == tombstone) {
                first_tombstone = slot;
            }
            continue;
        }
        if (mark - 1 < pairs &&
            key_equal(items[2 * (mark - 1)], key, h)) {
            out.slot = slot;
            out.pair = mark - 1;
            out.found = true;
            return out;
        }
    }
    out.slot = first_tombstone;
    return out;
}

std::uint32_t insertion_slot(const std::uint32_t* slots,
                             std::uint32_t slot_count, value key) {
    if (slots == nullptr || slot_count == 0) {
        return tombstone;
    }
    const std::uint32_t mask = slot_count - 1;
    const std::uint32_t start = start_slot(key, mask);
    std::uint32_t first_tombstone = tombstone;
    for (std::uint32_t step = 0; step < slot_count; ++step) {
        const std::uint32_t slot = (start + step) & mask;
        const std::uint32_t mark = slots[slot];
        if (mark == empty) {
            return first_tombstone != tombstone ? first_tombstone : slot;
        }
        if (mark == tombstone && first_tombstone == tombstone) {
            first_tombstone = slot;
        }
    }
    return first_tombstone;
}

void rebuild(std::uint32_t* slots, std::uint32_t slot_count,
             const value* items, std::uint32_t pairs, const heap& h) {
    (void)h;
    if (slots == nullptr || slot_count == 0) {
        return;
    }
    // every pair is inserted from scratch, and the heap reference goes unused
    // because rebuild hashes keys instead of comparing them
    std::memset(slots, 0, static_cast<std::size_t>(slot_count) *
                              sizeof(std::uint32_t));
    for (std::uint32_t p = 0; p < pairs; ++p) {
        const std::uint32_t slot = insertion_slot(slots, slot_count,
                                                  items[2 * p]);
        if (slot != tombstone) {
            slots[slot] = p + 1;
        }
    }
}

std::uint32_t locate_pair(const std::uint32_t* slots,
                          std::uint32_t slot_count, value key,
                          std::uint32_t pair) {
    if (slots == nullptr || slot_count == 0) {
        return tombstone;
    }
    const std::uint32_t mask = slot_count - 1;
    const std::uint32_t start = start_slot(key, mask);
    // the pair number survived the move but its slot did not, so this walks the
    // chain by hash until the entry that now belongs to it shows up
    for (std::uint32_t step = 0; step < slot_count; ++step) {
        const std::uint32_t slot = (start + step) & mask;
        const std::uint32_t mark = slots[slot];
        if (mark == empty) {
            return tombstone;
        }
        if (mark == tombstone) {
            continue;
        }
        if (mark - 1 == pair) {
            return slot;
        }
    }
    return tombstone;
}

} // namespace map_index
} // namespace virex
