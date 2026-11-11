#pragma once

#include "common/value.h"

#include <cstdint>

namespace virex {

class heap;

// map_slots holds pair numbers plus one. zero is an empty slot and the
// tombstone marks a pair removed by deletion. the index never stores pointers
// into the items buffer, so growing the pair storage does not invalidate it.
namespace map_index {

inline constexpr std::uint32_t empty = 0;
inline constexpr std::uint32_t tombstone = 0xffffffffu;

struct probe_result {
    std::uint32_t slot = tombstone;
    std::uint32_t pair = 0;
    bool found = false;
};

// smallest power of two that keeps pairs / slots under the 0.7 load factor
std::uint32_t capacity_for(std::uint32_t pairs);

// true when one more slot would cross the load factor, counting tombstones
bool needs_growth(std::uint32_t used, std::uint32_t capacity);

probe_result probe(const std::uint32_t* slots, std::uint32_t slot_count,
                   const value* items, std::uint32_t pairs, value key,
                   const heap& h);

// first reusable slot for a key that is known to be absent
std::uint32_t insertion_slot(const std::uint32_t* slots,
                             std::uint32_t slot_count, value key);

void rebuild(std::uint32_t* slots, std::uint32_t slot_count,
             const value* items, std::uint32_t pairs, const heap& h);

// find the slot that currently points at pair, starting from key's hash
// if it breaks its not my fault
std::uint32_t locate_pair(const std::uint32_t* slots,
                          std::uint32_t slot_count, value key,
                          std::uint32_t pair);

} // namespace map_index
} // namespace virex
// i gave up here
// no idea tbh
